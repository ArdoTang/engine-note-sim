#!/usr/bin/env python3
"""
treepack.py — 專案樹打包給 AI Agents 的零相依 Python 文字介面工具

功能：
1. 產生整包專案的 ASCII 樹狀結構（Tree）
2. 互動式文字介面勾選 / 取消勾選要打包的檔案或整個資料夾（也支援純 CLI 參數模式）
3. 預設排除不適合打包的文件格式、機密與 Lock 設定檔、Log、建置目錄與二進位檔，
   並自動套用專案根目錄的 .gitignore

用法範例：
  python3 treepack.py                     # 掃描目前目錄並進入互動式文字介面
  python3 treepack.py ./my-project        # 掃描指定專案目錄
  python3 treepack.py . -o context.md --all        # 直接打包所有未排除檔案
  python3 treepack.py . --format xml --tree-only   # 只輸出 XML 專案樹
"""

from __future__ import annotations

import argparse
import fnmatch
import os
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

# ---------------------------------------------------------------------------
# 預設排除規則分類（可視需求自行增減）
# ---------------------------------------------------------------------------
DEFAULT_RULE_CATEGORIES: List[Dict[str, object]] = [
    {
        "id": "deps_build",
        "name": "依賴與建置目錄",
        "enabled": True,
        "patterns": [
            "node_modules/", "dist/", "build/", ".next/", ".nuxt/", "out/",
            "target/", "vendor/", "__pycache__/", ".venv/", "venv/", "env/",
            ".pytest_cache/", ".mypy_cache/", ".ruff_cache/", "bin/", "obj/",
            ".gradle/", ".turbo/", ".cache/",
        ],
    },
    {
        "id": "vcs_ide",
        "name": "版本控制與 IDE",
        "enabled": True,
        "patterns": [
            ".git/", ".svn/", ".hg/", ".vscode/", ".idea/",
            ".DS_Store", "Thumbs.db", "desktop.ini", "*.iml",
        ],
    },
    {
        "id": "logs_temp",
        "name": "Log 與暫存檔",
        "enabled": True,
        "patterns": [
            "*.log", "*.tmp", "*.temp", "*.bak", "*.swp", "*.swo",
            "*.cache", "*.pid", "npm-debug.log*", "yarn-error.log*",
        ],
    },
    {
        "id": "config_secrets",
        "name": "設定檔、Lock 與機密",
        "enabled": True,
        "patterns": [
            ".env", ".env.*", "*.env",
            "*.pem", "*.key", "*.cert", "*.crt", "*.pfx", "*.p12", "id_rsa*",
            "secrets.*", "*.secrets.*", "credentials.*",
            "package-lock.json", "yarn.lock", "pnpm-lock.yaml", "bun.lockb",
            "Cargo.lock", "poetry.lock", "Pipfile.lock", "composer.lock", "go.sum",
            "tsconfig.tsbuildinfo", "*.eslintcache",
            "gradlew", "gradlew.bat", "gradle-wrapper.jar",
            "ic_launcher*.xml", "backup_rules.xml", "data_extraction_rules.xml",
            "ExampleUnitTest.kt", "ExampleInstrumentedTest.kt",
        ],
    },
    {
        "id": "binary_media_docs",
        "name": "圖片、影音、Office、PDF 與二進位",
        "enabled": True,
        "patterns": [
            "*.png", "*.jpg", "*.jpeg", "*.gif", "*.webp", "*.bmp", "*.ico",
            "*.tiff", "*.avif", "*.svg",
            "*.mp3", "*.mp4", "*.wav", "*.flac", "*.ogg", "*.avi", "*.mov",
            "*.mkv", "*.webm",
            "*.pdf", "*.doc", "*.docx", "*.xls", "*.xlsx", "*.ppt", "*.pptx",
            "*.odt", "*.ods",
            "*.zip", "*.tar", "*.gz", "*.tgz", "*.bz2", "*.xz", "*.rar", "*.7z",
            "*.exe", "*.dll", "*.so", "*.dylib", "*.bin", "*.wasm", "*.class",
            "*.pyc", "*.pyo",
            "*.ttf", "*.otf", "*.woff", "*.woff2", "*.eot",
            "*.db", "*.sqlite", "*.sqlite3", "*.mdb", "*.parquet", "*.pickle", "*.pkl",
        ],
    },
    {
        "id": "minified_coverage",
        "name": "壓縮檔、SourceMap 與測試報告",
        "enabled": True,
        "patterns": [
            "*.min.js", "*.min.css", "*.bundle.js", "*.map", "*.snap",
            "coverage/", ".nyc_output/", "htmlcov/",
        ],
    },
]

# 快速剪枝用：走訪 os.walk 時直接跳過超大型無關目錄（大幅加快掃描速度）
FAST_PRUNE_DIRS = {".git", "node_modules", "__pycache__", ".venv", "venv", ".svn", ".hg"}

LANG_MAP = {
    ".py": "python", ".js": "javascript", ".mjs": "javascript", ".cjs": "javascript",
    ".jsx": "jsx", ".ts": "typescript", ".tsx": "tsx", ".go": "go", ".rs": "rust",
    ".java": "java", ".kt": "kotlin", ".c": "c", ".h": "c", ".cpp": "cpp",
    ".hpp": "cpp", ".cs": "csharp", ".php": "php", ".rb": "ruby", ".swift": "swift",
    ".sh": "bash", ".bash": "bash", ".zsh": "bash", ".ps1": "powershell",
    ".html": "html", ".htm": "html", ".css": "css", ".scss": "scss", ".less": "less",
    ".json": "json", ".yaml": "yaml", ".yml": "yaml", ".toml": "toml",
    ".xml": "xml", ".md": "markdown", ".sql": "sql", ".graphql": "graphql",
    ".vue": "vue", ".svelte": "svelte", ".kts": "kotlin", ".keep": "text",
}


# ---------------------------------------------------------------------------
# 資料結構
# ---------------------------------------------------------------------------
@dataclass
class FileItem:
    rel_path: str
    abs_path: Path
    size: int
    is_binary: bool = False
    excluded: bool = False
    exclude_reason: str = ""
    selected: bool = True
    manual_override: Optional[bool] = None  # None=跟隨規則, True=強制保留, False=強制排除


@dataclass
class PatternRule:
    raw: str
    negated: bool
    regex: re.Pattern


# ---------------------------------------------------------------------------
# Pattern 比對與工具函式
# ---------------------------------------------------------------------------
def glob_to_regex(pattern: str) -> Optional[re.Pattern]:
    """將簡易 .gitignore / glob 樣式轉為 regex。"""
    p = pattern.strip()
    if not p:
        return None
    dir_only = p.endswith("/")
    if dir_only:
        p = p[:-1]
    anchored = p.startswith("/")
    if anchored:
        p = p[1:]
    has_slash = "/" in p

    # 安全跳脫 regex 特殊字元，再還原 **, *, ?
    escaped = re.escape(p)
    escaped = escaped.replace(r"\*\*", ".*")
    escaped = escaped.replace(r"\*", "[^/]*")
    escaped = escaped.replace(r"\?", "[^/]")

    if dir_only:
        expr = rf"^{escaped}(?:/.*)?$" if anchored else rf"(?:^|/){escaped}(?:/.*)?$"
    elif has_slash or anchored:
        expr = rf"^{escaped}(?:/.*)?$"
    else:
        expr = rf"(?:^|/){escaped}(?:/.*)?$"

    return re.compile(expr, re.IGNORECASE)


def parse_pattern_lines(lines: Sequence[str]) -> List[PatternRule]:
    rules: List[PatternRule] = []
    for raw in lines:
        s = raw.strip()
        if not s or s.startswith("#"):
            continue
        negated = s.startswith("!")
        pat = s[1:].strip() if negated else s
        rx = glob_to_regex(pat)
        if rx:
            rules.append(PatternRule(raw=s, negated=negated, regex=rx))
    return rules


def format_bytes(size: int) -> str:
    if size < 1024:
        return f"{size} B"
    if size < 1024 * 1024:
        return f"{size / 1024:.1f} KB"
    return f"{size / (1024 * 1024):.2f} MB"


def estimate_tokens(text: str) -> int:
    """粗估 Token 數（區分中日韓字元與一般 ASCII 字元）。"""
    cjk = sum(1 for ch in text if "\u4e00" <= ch <= "\u9fff")
    other = len(text) - cjk
    return int(cjk * 1.3 + other / 4 + 0.99)


def is_probably_binary(path: Path, max_check: int = 8192) -> bool:
    try:
        with path.open("rb") as f:
            chunk = f.read(max_check)
        return b"\x00" in chunk
    except OSError:
        return True


def read_text_safe(path: Path) -> str:
    for enc in ("utf-8", "utf-8-sig", "cp950", "latin-1"):
        try:
            return path.read_text(encoding=enc)
        except UnicodeDecodeError:
            continue
        except OSError as e:
            return f"[無法讀取檔案: {e}]"
    return "[無法解碼的檔案內容]"


def copy_to_clipboard(text: str) -> Tuple[bool, str]:
    """跨平台嘗試將文字寫入系統剪貼簿（無外部套件依賴）。"""
    commands = []
    if sys.platform == "darwin":
        commands.append(["pbcopy"])
    elif os.name == "nt":
        commands.append(["clip"])
    else:
        if shutil.which("wl-copy"):
            commands.append(["wl-copy"])
        if shutil.which("xclip"):
            commands.append(["xclip", "-selection", "clipboard"])
        if shutil.which("xsel"):
            commands.append(["xsel", "--clipboard", "--input"])

    for cmd in commands:
        try:
            subprocess.run(cmd, input=text.encode("utf-8"), check=True)
            return True, f"已透過 `{cmd[0]}` 複製到剪貼簿"
        except Exception:
            continue
    return False, "找不到可用的系統剪貼簿指令（請改用 w 指令存檔）"


# ---------------------------------------------------------------------------
# 核心掃描、排除與輸出邏輯
# ---------------------------------------------------------------------------
class TreePacker:
    def __init__(
        self,
        root: Path,
        max_kb: int = 500,
        respect_gitignore: bool = True,
        extra_excludes: Optional[List[str]] = None,
        include_exts: Optional[List[str]] = None,
        output_format: str = "markdown",
        include_tree: bool = True,
        include_content: bool = True,
        line_numbers: bool = True,
        show_excluded: bool = False,
        scan_pruned_dirs: bool = False,
    ) -> None:
        self.root = root.resolve()
        self.max_kb = max_kb
        self.respect_gitignore = respect_gitignore
        self.extra_excludes = extra_excludes or []
        self.include_exts = {
            e.lower() if e.startswith(".") else f".{e.lower()}"
            for e in (include_exts or [])
            if e.strip()
        }
        self.output_format = output_format
        self.include_tree = include_tree
        self.include_content = include_content
        self.line_numbers = line_numbers
        self.show_excluded = show_excluded
        self.scan_pruned_dirs = scan_pruned_dirs

        self.categories: List[Dict[str, object]] = [
            {**cat, "patterns": list(cat["patterns"])}  # type: ignore[arg-type]
            for cat in DEFAULT_RULE_CATEGORIES
        ]
        self.gitignore_rules: List[PatternRule] = []
        self.items: List[FileItem] = []

    def scan(self) -> None:
        """掃描專案目錄並讀取 .gitignore。"""
        gitignore_path = self.root / ".gitignore"
        if gitignore_path.is_file():
            gi_text = read_text_safe(gitignore_path)
            self.gitignore_rules = parse_pattern_lines(gi_text.splitlines())
        else:
            self.gitignore_rules = []

        found: List[FileItem] = []
        pruned_dirs = set() if self.scan_pruned_dirs else FAST_PRUNE_DIRS

        for dirpath, dirnames, filenames in os.walk(self.root):
            # 排序確保輸出一致
            dirnames.sort(key=str.lower)
            filenames.sort(key=str.lower)

            # 若不強制展開超大型目錄，直接剪枝提升效能
            if pruned_dirs:
                dirnames[:] = [d for d in dirnames if d not in pruned_dirs]

            base = Path(dirpath)
            for fname in filenames:
                abs_path = base / fname
                try:
                    size = abs_path.stat().st_size
                except OSError:
                    continue
                rel_path = abs_path.relative_to(self.root).as_posix()
                found.append(FileItem(rel_path=rel_path, abs_path=abs_path, size=size))

        self.items = found
        self.apply_rules(reset_manual=True)

    def apply_rules(self, reset_manual: bool = False) -> Dict[str, int]:
        """依據目前啟用的規則重新計算 excluded / selected 狀態。"""
        cat_matchers: List[Tuple[str, str, List[PatternRule]]] = []
        cat_hits: Dict[str, int] = {}
        for cat in self.categories:
            cid = str(cat["id"])
            cat_hits[cid] = 0
            if cat["enabled"]:
                rules = parse_pattern_lines(cat["patterns"])  # type: ignore[arg-type]
                cat_matchers.append((cid, str(cat["name"]), rules))

        extra_rules = parse_pattern_lines(self.extra_excludes)
        max_bytes = self.max_kb * 1024

        for item in self.items:
            if reset_manual:
                item.manual_override = None

            excluded = False
            reason = ""

            # 1. 預設分類規則
            for cid, cname, rules in cat_matchers:
                if any(r.regex.search(item.rel_path) for r in rules):
                    excluded = True
                    reason = cname
                    cat_hits[cid] += 1
                    break

            # 2. --include-ext 白名單過濾（若有指定）
            if not excluded and self.include_exts:
                ext = Path(item.rel_path).suffix.lower()
                if ext not in self.include_exts:
                    excluded = True
                    reason = f"副檔名不在白名單 ({ext or '無'})"

            # 3. 檔案大小上限
            if not excluded and item.size > max_bytes:
                excluded = True
                reason = f"超過 {self.max_kb} KB"

            # 4. .gitignore 規則
            if self.respect_gitignore and self.gitignore_rules:
                for rule in self.gitignore_rules:
                    if rule.regex.search(item.rel_path):
                        if rule.negated:
                            excluded = False
                            reason = ""
                        elif not excluded:
                            excluded = True
                            reason = f".gitignore ({rule.raw})"

            # 5. 自訂額外規則（最高優先權，支援 ! 強制保留）
            if extra_rules:
                for rule in extra_rules:
                    if rule.regex.search(item.rel_path):
                        if rule.negated:
                            excluded = False
                            reason = ""
                        else:
                            excluded = True
                            reason = f"自訂規則 ({rule.raw})"

            # 6. 若未排除，再檢查是否為二進位內容
            if not excluded:
                item.is_binary = is_probably_binary(item.abs_path)
                if item.is_binary:
                    excluded = True
                    reason = "二進位內容"

            item.excluded = excluded
            item.exclude_reason = reason

            if item.manual_override is True:
                item.selected = True
            elif item.manual_override is False:
                item.selected = False
            else:
                item.selected = not excluded

        return cat_hits

    def get_selected_items(self) -> List[FileItem]:
        return [i for i in self.items if i.selected]

    def get_visible_items(self, query: str = "") -> List[FileItem]:
        q = query.strip().lower()
        out = []
        for item in self.items:
            if not self.show_excluded and item.excluded and not item.selected:
                continue
            if q and q not in item.rel_path.lower():
                continue
            out.append(item)
        return out

    def build_ascii_tree(self, items: Sequence[FileItem]) -> str:
        tree: Dict[str, dict] = {}
        for item in items:
            parts = item.rel_path.split("/")
            curr = tree
            for part in parts[:-1]:
                curr = curr.setdefault(part, {})
            curr[parts[-1]] = None  # None 代表檔案

        lines = [f"{self.root.name}/"]

        def walk(node: Dict[str, dict], prefix: str) -> None:
            # 資料夾排在檔案前面
            entries = sorted(node.items(), key=lambda kv: (kv[1] is None, kv[0].lower()))
            for idx, (name, child) in enumerate(entries):
                is_last = idx == len(entries) - 1
                connector = "└── " if is_last else "├── "
                next_prefix = prefix + ("    " if is_last else "│   ")
                if child is None:
                    lines.append(f"{prefix}{connector}{name}")
                else:
                    lines.append(f"{prefix}{connector}{name}/")
                    walk(child, next_prefix)

        walk(tree, "")
        return "\n".join(lines)

    def format_body(self, text: str) -> str:
        if not self.line_numbers:
            return text
        lines = text.splitlines()
        pad = len(str(max(len(lines), 1)))
        return "\n".join(f"{idx:>{pad}} | {line}" for idx, line in enumerate(lines, 1))

    def render_output(self) -> str:
        selected = sorted(self.get_selected_items(), key=lambda x: x.rel_path)
        if not selected:
            return "（未選取任何檔案）"

        tree_text = self.build_ascii_tree(selected)
        parts: List[str] = []

        if self.output_format == "xml":
            parts.append(f'<project name="{self.root.name}">')
            if self.include_tree:
                parts.append(f"  <project_tree>\n{tree_text}\n  </project_tree>")
            if self.include_content:
                parts.append("  <files>")
                for item in selected:
                    body = self.format_body(read_text_safe(item.abs_path))
                    parts.append(
                        f'    <file path="{item.rel_path}">\n<![CDATA[\n{body}\n]]>\n    </file>'
                    )
                parts.append("  </files>")
            parts.append("</project>")
        elif self.output_format == "plain":
            if self.include_tree:
                parts.append(f"=== PROJECT TREE: {self.root.name} ===")
                parts.append(tree_text)
                parts.append("")
            if self.include_content:
                for item in selected:
                    body = self.format_body(read_text_safe(item.abs_path))
                    parts.append(f"=== FILE: {item.rel_path} ===")
                    parts.append(body)
                    parts.append("")
        else:
            # markdown
            parts.append(f"# Project: {self.root.name}")
            parts.append("")
            if self.include_tree:
                parts.append("## Project Structure")
                parts.append("```text")
                parts.append(tree_text)
                parts.append("```")
                parts.append("")
            if self.include_content:
                parts.append("## File Contents")
                parts.append("")
                for item in selected:
                    ext = Path(item.rel_path).suffix.lower()
                    lang = LANG_MAP.get(ext, ext.lstrip(".") or "text")
                    body = self.format_body(read_text_safe(item.abs_path))
                    fence = "````" if "```" in body else "```"
                    parts.append(f"### `{item.rel_path}`")
                    parts.append(f"{fence}{lang}")
                    parts.append(body)
                    parts.append(fence)
                    parts.append("")

        return "\n".join(parts)


# ---------------------------------------------------------------------------
# 互動式文字介面 (Interactive Text UI)
# ---------------------------------------------------------------------------
def parse_index_spec(spec: str, max_len: int) -> List[int]:
    """支援 '1', '1 3 5', '2-6', '1,3-5' 等編號輸入（1-based 轉 0-based）。"""
    result: List[int] = []
    for token in re.split(r"[\s,]+", spec.strip()):
        if not token:
            continue
        if "-" in token:
            parts = token.split("-", 1)
            if parts[0].isdigit() and parts[1].isdigit():
                start, end = int(parts[0]), int(parts[1])
                for i in range(min(start, end), max(start, end) + 1):
                    if 1 <= i <= max_len:
                        result.append(i - 1)
        elif token.isdigit():
            i = int(token)
            if 1 <= i <= max_len:
                result.append(i - 1)
    return sorted(set(result))


def print_header(packer: TreePacker) -> None:
    selected = packer.get_selected_items()
    excluded_count = sum(1 for i in packer.items if i.excluded)
    total_size = sum(i.size for i in selected)
    est_tokens = int(total_size / 3.8)  # 列表顯示用快速估算

    print("\n" + "=" * 72)
    print(f" TreePack CLI  |  專案: {packer.root.name} ({packer.root})")
    print(
        f" 已選: {len(selected)}/{len(packer.items)}  |  排除: {excluded_count}  |  "
        f"大小: {format_bytes(total_size)}  |  預估 ≈ {est_tokens:,} tokens"
    )
    print(
        f" 格式: {packer.output_format}  |  "
        f"Tree: {'ON' if packer.include_tree else 'OFF'}  |  "
        f"內容: {'ON' if packer.include_content else 'OFF'}  |  "
        f"顯示排除: {'ON' if packer.show_excluded else 'OFF'}"
    )
    print("=" * 72)


def print_file_list(packer: TreePacker, visible: List[FileItem]) -> List[FileItem]:
    if not visible:
        print(" （沒有符合條件的檔案）")
        return visible

    # 建立編號與樹狀縮排顯示
    width = len(str(len(visible)))
    for idx, item in enumerate(visible, 1):
        mark = "[x]" if item.selected else "[ ]"
        depth = item.rel_path.count("/")
        indent = "  " * depth
        name = item.rel_path.split("/")[-1]
        extra = f"  ({item.exclude_reason})" if item.excluded else f"  {format_bytes(item.size)}"
        print(f" {idx:>{width}}. {mark} {indent}{name}{extra}")
    return visible


def print_help() -> None:
    print(
        """
指令說明：
  <編號>          切換勾選狀態，例如：1  或  2-5  或  1,3,7
  d <路徑關鍵字>  切換整個資料夾（符合該路徑前綴的所有檔案）
  a               全選目前顯示的檔案
  n               全不選目前顯示的檔案
  i               反選目前顯示的檔案
  s <關鍵字>      搜尋/篩選檔名（直接輸入 s 清除篩選）
  e               切換「顯示已排除檔案」
  r               查看 / 切換預設排除分類規則
  t               列印目前選取檔案的 ASCII 專案樹
  f               切換輸出格式 (markdown -> xml -> plain)
  ln              切換行號顯示
  p               預覽打包後的開頭內容
  c               複製打包結果到系統剪貼簿
  w [檔名]        輸出打包檔案（預設：<專案名>-context.<副檔名>）
  h / ?           顯示此指令說明
  q               離開
"""
    )


def manage_rules_menu(packer: TreePacker) -> None:
    while True:
        hits = packer.apply_rules(reset_manual=False)
        print("\n--- 排除規則分類 ---")
        for idx, cat in enumerate(packer.categories, 1):
            mark = "[x]" if cat["enabled"] else "[ ]"
            cid = str(cat["id"])
            print(f" {idx}. {mark} {cat['name']}  (目前排除 {hits.get(cid, 0)} 檔)")
        print(f" g. [{'x' if packer.respect_gitignore else ' '}] 套用 .gitignore ({len(packer.gitignore_rules)} 條規則)")
        print(f" m. 單檔大小上限：{packer.max_kb} KB")
        print(f" x. 自訂額外排除規則 ({len(packer.extra_excludes)} 條)：{', '.join(packer.extra_excludes) or '無'}")
        print(" 輸入編號切換啟用、輸入 a <規則> 新增自訂規則、輸入 b 返回")

        cmd = input("rules> ").strip()
        if not cmd or cmd.lower() == "b":
            return
        if cmd.isdigit():
            i = int(cmd) - 1
            if 0 <= i < len(packer.categories):
                cat = packer.categories[i]
                cat["enabled"] = not bool(cat["enabled"])
                packer.apply_rules(reset_manual=True)
        elif cmd.lower() == "g":
            packer.respect_gitignore = not packer.respect_gitignore
            packer.apply_rules(reset_manual=True)
        elif cmd.lower() == "m":
            val = input("請輸入新的單檔上限 KB（例如 300）: ").strip()
            if val.isdigit() and int(val) > 0:
                packer.max_kb = int(val)
                packer.apply_rules(reset_manual=True)
        elif cmd.lower().startswith("a "):
            pat = cmd[2:].strip()
            if pat:
                packer.extra_excludes.append(pat)
                packer.apply_rules(reset_manual=True)
                print(f"已新增排除規則：{pat}")


def run_interactive(packer: TreePacker) -> None:
    search_query = ""
    print("輸入 h 查看指令說明。")

    while True:
        print_header(packer)
        if search_query:
            print(f" [篩選中: '{search_query}']（輸入 s 清除）")
        visible = packer.get_visible_items(search_query)
        print_file_list(packer, visible)

        try:
            raw = input("\ntreepack (h 說明)> ").strip()
        except (EOFError, KeyboardInterrupt):
            print("\n已離開。")
            break

        if not raw:
            continue

        parts = raw.split(maxsplit=1)
        cmd = parts[0].lower()
        arg = parts[1].strip() if len(parts) > 1 else ""

        if cmd in ("q", "quit", "exit"):
            break
        elif cmd in ("?", "h", "help"):
            print_help()
            input("按 Enter 繼續...")
        elif cmd == "a":
            for item in visible:
                item.selected = True
                item.manual_override = True
        elif cmd == "n":
            for item in visible:
                item.selected = False
                item.manual_override = False
        elif cmd == "i":
            for item in visible:
                item.selected = not item.selected
                item.manual_override = item.selected
        elif cmd == "e":
            packer.show_excluded = not packer.show_excluded
        elif cmd == "s":
            search_query = arg
        elif cmd == "r":
            manage_rules_menu(packer)
        elif cmd == "t":
            selected = packer.get_selected_items()
            print("\n" + packer.build_ascii_tree(selected))
            input("\n按 Enter 繼續...")
        elif cmd == "f":
            order = ["markdown", "xml", "plain"]
            packer.output_format = order[(order.index(packer.output_format) + 1) % len(order)]
        elif cmd == "ln":
            packer.line_numbers = not packer.line_numbers
        elif cmd == "p":
            out = packer.render_output()
            preview = out[:2500]
            print("\n--- 預覽輸出 ---")
            print(preview)
            if len(out) > 2500:
                print(f"\n...（略過其餘 {len(out) - 2500:,} 字元）")
            print(f"\n預估完整 Tokens: {estimate_tokens(out):,}")
            input("\n按 Enter 繼續...")
        elif cmd == "c":
            out = packer.render_output()
            ok, msg = copy_to_clipboard(out)
            print(f"{msg}（共 {len(out):,} 字元，約 {estimate_tokens(out):,} tokens）")
        elif cmd == "w":
            ext = {"markdown": "md", "xml": "xml", "plain": "txt"}[packer.output_format]
            target = Path(arg) if arg else Path(f"{packer.root.name}-context.{ext}")
            out = packer.render_output()
            target.write_text(out, encoding="utf-8")
            print(
                f"已寫入 {target.resolve()} "
                f"（{len(packer.get_selected_items())} 檔，約 {estimate_tokens(out):,} tokens）"
            )
        elif cmd == "d" and arg:
            prefix = arg.rstrip("/") + "/"
            # matched = [it for it in packer.items if it.rel_path.startswith(prefix) or arg in it.rel_path]
            matched = [it for it in packer.items if it.rel_path.startswith(prefix) or arg in it.rel_path]

            if not matched:
                print(f"找不到符合 '{arg}' 的檔案。")
            else:
                target_state = not all(it.selected for it in matched)
                for it in matched:
                    it.selected = target_state
                    it.manual_override = target_state
                print(f"已將 {len(matched)} 個符合項目設為 {'選取' if target_state else '取消選取'}。")
        elif re.match(r"^[\d,\s-]+$", raw):
            indices = parse_index_spec(raw, len(visible))
            if not indices:
                print("無效的編號。")
            for idx in indices:
                item = visible[idx]
                item.selected = not item.selected
                item.manual_override = item.selected
        else:
            print("未知指令，輸入 h 查看指令說明。")


# ---------------------------------------------------------------------------
# CLI 入口
# ---------------------------------------------------------------------------
def build_arg_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        description="TreePack CLI — 將專案樹與選定檔案打包給 AI Agents（零外部相依）"
    )
    p.add_argument("path", nargs="?", default=".", help="目標專案目錄（預設：目前目錄）")
    p.add_argument("-o", "--output", help="輸出檔案路徑（指定後將直接輸出，不進入互動介面）")
    p.add_argument("--all", action="store_true", help="直接打包所有未排除檔案（不進入互動介面）")
    p.add_argument("--format", choices=["markdown", "xml", "plain"], default="markdown", help="輸出格式")
    p.add_argument("--tree-only", action="store_true", help="只輸出專案樹，不含檔案內容")
    p.add_argument("--no-tree", action="store_true", help="不包含專案樹，只輸出檔案內容")
    p.add_argument("--line-numbers", action="store_true", help="在檔案內容加上行號")
    p.add_argument("--max-kb", type=int, default=500, help="單檔大小上限 KB（預設 500）")
    p.add_argument("--exclude", action="append", default=[], help="額外排除的 glob 規則（可重複指定）")
    p.add_argument("--include-ext", help="只包含指定副檔名（逗號分隔，如 .py,.ts,.md）")
    p.add_argument("--no-gitignore", action="store_true", help="不要套用專案內的 .gitignore")
    p.add_argument("--show-excluded", action="store_true", help="互動介面預設顯示已排除的檔案")
    p.add_argument("--copy", action="store_true", help="非互動模式下同時複製結果到剪貼簿")
    return p


def main(argv: Optional[Sequence[str]] = None) -> int:
    args = build_arg_parser().parse_args(argv)
    target = Path(args.path).expanduser().resolve()
    if not target.is_dir():
        print(f"錯誤：找不到目錄 {target}", file=sys.stderr)
        return 1

    inc_exts = [e.strip() for e in args.include_ext.split(",")] if args.include_ext else []

    packer = TreePacker(
        root=target,
        max_kb=args.max_kb,
        respect_gitignore=not args.no_gitignore,
        extra_excludes=args.exclude,
        include_exts=inc_exts,
        output_format=args.format,
        include_tree=not args.no_tree,
        include_content=not args.tree_only,
        line_numbers=args.line_numbers,
        show_excluded=args.show_excluded,
    )
    packer.scan()

    non_interactive = bool(args.output or args.all or args.tree_only or args.copy)
    if non_interactive:
        out = packer.render_output()
        if args.output:
            out_path = Path(args.output).expanduser()
            out_path.write_text(out, encoding="utf-8")
            print(
                f"已打包 {len(packer.get_selected_items())} 個檔案至 {out_path.resolve()} "
                f"（約 {estimate_tokens(out):,} tokens）"
            )
        else:
            print(out)
        if args.copy:
            ok, msg = copy_to_clipboard(out)
            print(msg, file=sys.stderr)
        return 0

    run_interactive(packer)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
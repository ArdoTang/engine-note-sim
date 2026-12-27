import { defineConfig } from 'vite';
import { VitePWA } from 'vite-plugin-pwa';

export default defineConfig({
  base: '/engine-note-sim/',
  plugins: [
    VitePWA({
      registerType: 'autoUpdate',
      includeAssets: ['engine-worklet.js', 'wasm/engine_synth.wasm', 'icons/icon.svg'],
      manifest: {
        name: 'ENGINE NOTE SIM',
        short_name: 'EngineSim',
        description: 'Four-stroke motorcycle engine sound synthesizer powered by C++17 DSP & WebAssembly.',
        theme_color: '#07090D',
        background_color: '#07090D',
        display: 'standalone',
        orientation: 'portrait',
        start_url: '/engine-note-sim/',
        scope: '/engine-note-sim/',
        icons: [
          {
            src: 'icons/icon.svg',
            sizes: 'any',
            type: 'image/svg+xml',
            purpose: 'any maskable',
          },
        ],
      },
      workbox: {
        globPatterns: ['**/*.{js,css,html,svg,png,wasm}'],
      },
    }),
  ],
  build: {
    target: 'es2022',
    outDir: 'dist',
  },
});

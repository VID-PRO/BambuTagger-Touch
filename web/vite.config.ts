import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

// Relative base so the built bundle can be embedded into the firmware and
// served from the device root (or from any sub path in a hosted preview).
export default defineConfig({
  plugins: [react()],
  base: './',
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    target: 'es2020',
    cssCodeSplit: false,
    assetsInlineLimit: 0,
    rollupOptions: {
      output: {
        entryFileNames: 'assets/app.js',
        chunkFileNames: 'assets/[name].js',
        assetFileNames: (info) => {
          const name = info.names?.[0] ?? info.name ?? '';
          if (name.endsWith('.css')) return 'assets/app.css';
          if (/\.(woff2?|ttf|otf)$/i.test(name)) return 'assets/fonts/[name][extname]';
          return 'assets/[name][extname]';
        },
      },
    },
  },
  server: {
    host: '127.0.0.1',
    port: 5180,
  },
});

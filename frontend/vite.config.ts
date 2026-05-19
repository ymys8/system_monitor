import { defineConfig, Plugin } from 'vite';

function removeModuleType(): Plugin {
  return {
    name: 'remove-module-type',
    transformIndexHtml(html: string): string {
      return html
        .replace(/<script type="module" crossorigin/g, '<script')
        .replace(/<link rel="stylesheet" crossorigin/g, '<link rel="stylesheet"');
    },
  };
}

export default defineConfig({
  plugins: [removeModuleType()],

  build: {
    outDir:      '../static',
    emptyOutDir: true,

    modulePreload: false,

    rollupOptions: {
      output: {
        entryFileNames: '[name].js',
        chunkFileNames: '[name].js',
        assetFileNames: '[name][extname]',
        inlineDynamicImports: true,
      },
    },
  },
});
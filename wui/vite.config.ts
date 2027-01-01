import adapter from '@sveltejs/adapter-static';
import { sveltekit } from '@sveltejs/kit/vite';
import { vitePreprocess } from '@sveltejs/vite-plugin-svelte';
import tailwindcss from '@tailwindcss/vite';
import { defineConfig, type Plugin } from 'vite';

import { createLocalSnapshotPlugin } from './src/lib/local-snapshot-fs.ts';

// Rewrites two lines in third-party bundles that the bundler would otherwise warn about.
const vendorFixes: Plugin = {
  name: 'vendor-fixes',
  transform(code, id) {
    // Indirect eval runs in global scope, like the <script> tag it stands in for.
    if (id.includes('/@wistia/wistia-player/')) return code.replace('return eval(src);', 'return (0, eval)(src);');
    // A CommonJS export guard left inside an ES module, where `exports` does not exist.
    if (id.includes('/dashjs/')) return code.replace('"undefined"!=typeof exports&&', 'false&&');
  },
};

export default defineConfig({
  plugins: [
    vendorFixes,
    createLocalSnapshotPlugin(),
    tailwindcss(),
    sveltekit({
      compilerOptions: {
        // Force runes mode for the project, except for libraries. Can be removed in svelte 6.
        runes: ({ filename }) => (filename.split(/[/\\]/).includes('node_modules') ? undefined : true),
      },
      adapter: adapter({ fallback: '404.html' }),
      preprocess: vitePreprocess(),
    }),
  ],
  build: {
    sourcemap: false,
    cssMinify: 'lightningcss',
    target: 'esnext',
    assetsInlineLimit: 4096,
    // Video SDKs (<Media>) and Shiki grammars (<CodeBlock>) are large single files, loaded on demand.
    chunkSizeWarningLimit: 900,
    rolldownOptions: {
      checks: { pluginTimings: false },
    },
  },
  optimizeDeps: {
    include: [
      '@lucide/svelte',
      '@videojs/html',
      'bits-ui',
      'clsx',
      'mode-watcher',
      'tailwind-merge',
      'tailwind-variants',
    ],
  },
});

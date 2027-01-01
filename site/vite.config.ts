import { cloudflare } from "@cloudflare/vite-plugin";
import { defineConfig } from "vite";

// Do not expose a database explorer or retain request traces on the dev port.
process.env.X_LOCAL_EXPLORER = "false";
process.env.X_LOCAL_OBSERVABILITY = "false";
const previewOrigin = process.env.PUBLIC_ORIGIN || process.env.PUBLIC_URL;

export default defineConfig(({ command, mode }) => ({
  plugins: [
    {
      name: "private-dev-paths",
      enforce: "pre",
      configureServer({ middlewares }) {
        // Vite can serve HTML directly. Also stop disabled local tooling from
        // forwarding back into the Worker through the dev asset handler.
        for (const path of ["/views", "/cdn-cgi/local"]) {
          middlewares.use(path, (_, response) => response.writeHead(404).end());
        }
      },
    },
    cloudflare({ remoteBindings: false, inspectorPort: false }),
  ],
  define: { __LOCAL_DEV__: command === "serve" && mode === "development" },
  environments: { ssr: { build: { sourcemap: false } } },
  server: {
    host: "127.0.0.1",
    port: Number(process.env.PORT || 8787),
    strictPort: true,
    cors: false,
    fs: { allow: ["public"] },
    allowedHosts: previewOrigin ? [new URL(previewOrigin).hostname] : [],
  },
}));

import { bindings, defineConfig } from "cf/config";
import * as entrypoint from "./src/index.ts" with { type: "cf-worker" };

export default defineConfig(({ mode }) => {
  // PUBLIC_URL is the preview URL when a dev proxy rewrites Host.
  const origin = process.env.PUBLIC_ORIGIN || (mode === "development" && process.env.PUBLIC_URL) || "";
  return {
    worker: {
      name: "panedrift",
      compatibilityDate: "2026-12-17",
      entrypoint,
      workersDev: false,
      previewUrls: false,
      assets: { runWorkerFirst: true, htmlHandling: "none" },
      observability: { enabled: false, traces: { enabled: false } },
      env: {
        ASSETS: bindings.assets(),
        PUBLIC_ORIGIN: bindings.text(origin.replace(/\/$/, "")),
      },
    },
  };
});

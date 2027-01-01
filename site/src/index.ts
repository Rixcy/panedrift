import home from "../views/home.html?raw";
import privacy from "../views/privacy.html?raw";

// Replaced by Vite. Every build, even `build --mode development`, sets this to false.
declare const __LOCAL_DEV__: boolean;

const csp = [
  "default-src 'self'",
  "script-src 'self'",
  "style-src 'self' 'unsafe-inline'",
  "img-src 'self' data:",
  "object-src 'none'",
  "base-uri 'none'",
  "form-action 'none'",
  "frame-ancestors 'none'",
].join("; ");

// Never interpolate arbitrary Host or forwarded headers in HTML, JSON-LD or XML.
function siteOrigin(url: URL, configured: string): string {
  if (/^https:\/\/[a-z0-9.-]+(?::\d+)?$/.test(configured) && URL.canParse(configured)) {
    return new URL(configured).origin;
  }
  const local = __LOCAL_DEV__ && !configured && ["localhost", "127.0.0.1", "[::1]"].includes(url.hostname);
  return local ? url.origin : "http://localhost";
}

function html(template: string, origin: string) {
  return new Response(template.replaceAll("{{origin}}", origin), {
    headers: { "Content-Type": "text/html; charset=utf-8" },
  });
}

async function route(request: Request, env: Env, url: URL): Promise<Response> {
  if (request.method !== "GET" && request.method !== "HEAD") {
    return new Response("Method not allowed", { status: 405, headers: { Allow: "GET, HEAD" } });
  }
  const site = siteOrigin(url, env.PUBLIC_ORIGIN);
  switch (url.pathname) {
    case "/": return html(home, site);
    case "/privacy": return html(privacy, site);
    case "/robots.txt": return new Response(`User-agent: *\nAllow: /\nSitemap: ${site}/sitemap.xml\n`);
    case "/sitemap.xml":
      return new Response(`<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">
  <url><loc>${site}/</loc></url>
  <url><loc>${site}/privacy</loc></url>
</urlset>`, { headers: { "Content-Type": "application/xml; charset=utf-8" } });
    default: return env.ASSETS.fetch(request);
  }
}

export default {
  async fetch(request, env): Promise<Response> {
    const url = new URL(request.url);
    const response = await route(request, env, url);
    const headers = new Headers(response.headers);
    headers.set("Content-Security-Policy", csp);
    headers.set("X-Content-Type-Options", "nosniff");
    headers.set("X-Frame-Options", "DENY");
    headers.set("Referrer-Policy", "no-referrer");
    headers.set("Permissions-Policy", "camera=(), microphone=(), geolocation=()");
    if (url.protocol === "https:") headers.set("Strict-Transport-Security", "max-age=31536000");
    return new Response(request.method === "HEAD" ? null : response.body, { status: response.status, headers });
  },
} satisfies ExportedHandler<Env>;

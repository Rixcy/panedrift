import assert from "node:assert/strict";
import { after, before, test } from "node:test";
import { createTestServer } from "@cloudflare/test-server";
import { bindings } from "cf/config";

const origin = "https://panedrift.example";
const server = createTestServer({
  remoteBindings: false,
  workers: [{ projectDir: ".", envOverrides: { PUBLIC_ORIGIN: bindings.text(origin) } }],
});

before(() => server.listen());
after(() => server.close());

test("pages use only the configured origin and carry the security headers", async () => {
  for (const path of ["/", "/privacy"]) {
    const response = await server.fetch(`https://unexpected.example${path}`);
    assert.equal(response.status, 200);
    assert.match(response.headers.get("content-type") ?? "", /text\/html/);
    assert.match(response.headers.get("content-security-policy") ?? "", /frame-ancestors 'none'/);
    const html = await response.text();
    assert.ok(html.includes(`<link rel="canonical" href="${origin}${path}">`));
    assert.doesNotMatch(html, /\{\{|unexpected\.example/);
  }
  const sitemap = await (await server.fetch("/sitemap.xml")).text();
  assert.deepEqual(sitemap.match(/<loc>.*?<\/loc>/g), [`<loc>${origin}/</loc>`, `<loc>${origin}/privacy</loc>`]);
});

test("every local file and page the site links to exists", async () => {
  for (const page of ["/", "/privacy"]) {
    const html = await (await server.fetch(page)).text();
    const css = await Promise.all([...html.matchAll(/href="(\/[^"]+\.css)"/g)]
      .map(async ([, path]) => (await server.fetch(path)).text()));
    const links = [html, ...css].flatMap(text => [...text.matchAll(/(?:href|src)="(\/[^"#]*)"|url\('(\/[^']+)'\)/g)]);
    assert.ok(links.length > 0);
    for (const [, attribute, url] of links) {
      const path = attribute ?? url;
      const response = await server.fetch(path);
      assert.equal(response.status, 200, path);
      await response.arrayBuffer();
    }
  }
});

test("unknown paths are 404 and writes are refused", async () => {
  for (const path of ["/missing", "/views/home.html"]) assert.equal((await server.fetch(path)).status, 404);
  const response = await server.fetch("/", { method: "POST", body: "{}" });
  assert.equal(response.status, 405);
  assert.equal(response.headers.get("allow"), "GET, HEAD");
});

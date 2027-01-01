# Panedrift site

A small Cloudflare Worker serves the landing page and privacy page, adds the security headers and fills in the site's address. It has no database, accounts or secrets. Downloads link to GitHub Releases.

## Work on it locally

Run these from `site/` with Node 26 and npm. You don't need a Cloudflare account.

```sh
npm ci
npm run dev
```

`dev` listens on loopback port **8787**. Use `PORT=9000 npm run dev` for another port. Behind a proxy or tunnel, set `PUBLIC_URL` to the HTTPS address you open in the browser.

Before sending a change, run:

```sh
npm run check
npm test
npm run dry-run
```

`check` generates the Worker types and runs TypeScript. `test` runs requests against a local Worker. `dry-run` builds the deployment without uploading it.

Pages live in `views/`, where `{{origin}}` becomes the configured address. Styles, scripts, fonts and images live in `public/`. The security policy blocks inline scripts and files from other sites.

## Deploy

Set `PUBLIC_ORIGIN` to the site's HTTPS origin, without a path. It is used for canonical links, share images and the sitemap.

```sh
PUBLIC_ORIGIN=https://panedrift.example npx cf deploy
```

`workers.dev` and preview URLs are off, so add a custom domain or route for the Worker in Cloudflare. Forks should also change the GitHub links in `views/`.

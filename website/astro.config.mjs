import { defineConfig } from "astro/config";
export default defineConfig({
  site: "https://vincela.com",
  base: "/thickmarks/",
  trailingSlash: "always",
  output: "static",
  build: { inlineStylesheets: "never" },
});

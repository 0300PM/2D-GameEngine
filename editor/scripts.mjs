import { readFileSync, writeFileSync } from "node:fs";

const html = readFileSync("index.single.html", "utf8");
const js = readFileSync("dist/assets/index.js", "utf8");
const css = readFileSync("dist/assets/index.css", "utf8");
const output = html
  .replace("%SCRIPT%", js.replace(/<\/script>/g, "<\\/script>"))
  .replace("</head>", `<style>${css}</style>\n  </head>`);
writeFileSync("dist/b2d-editor.html", output);
console.log("dist/b2d-editor.html", output.length, "bytes");

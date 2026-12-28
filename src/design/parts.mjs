// Pictures that are there already are left: delete one to have it drawn again.
// Cuts the approved pictures into the parts the App draws: each card of the menu, chosen and not, with 56 px around it for its light, and
// the emblems of Settings with 8 px around them; and the buttons of the bottom line. Usage: node parts.mjs <temporary folder>   (writes app/g-drive-downloader/images)
import fs from "node:fs"; import path from "node:path"; import { execFile } from "node:child_process";
import { buttons, svg } from "../buttons/buttons.mjs";
import { pathToFileURL, fileURLToPath } from "node:url";
const tmp = path.resolve(process.argv[2]), here = path.dirname(fileURLToPath(import.meta.url)), url = (p) => pathToFileURL(p).href;
const app = path.join(here, "../../app/g-drive-downloader"), out = path.join(app, "images");
const EDGE = "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe";
fs.mkdirSync(tmp, { recursive: true }); fs.mkdirSync(out, { recursive: true });
const run = (args) => new Promise((ok) => execFile(EDGE, args, { timeout: 25000 }, () => ok()));
const all = [];
async function draw(name, html, w, h) {
	const page = path.join(tmp, name + ".html"), png = path.join(out, name + ".png");
	fs.writeFileSync(page, html.replaceAll("FONT", url(path.join(app, "font.ttf"))).replaceAll("HERE", url(here)));
	for (let i = 0; i < 3 && !fs.existsSync(png); i++) await run(["--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", `--user-data-dir=${path.join(tmp, "edge-" + name + i)}`,
		"--force-device-scale-factor=1", `--window-size=${w},${h}`, "--default-background-color=00000000", `--screenshot=${png}`, url(page)]);
	if (!fs.existsSync(png)) throw new Error("no picture: " + png);
}
const shot = (...a) => all.push(a);
const menu = fs.readFileSync(path.join(here, "menu.html"), "utf8"), style = menu.slice(0, menu.indexOf("<body")).replaceAll("background:#0a1226;font-family", "font-family");
const cards = menu.split("\n").filter((l) => l.startsWith("<div class=c "));
["games", "cards", "covers", "overlays", "settings"].forEach((name, n) => {
	const at = cards[n].replace(/style="left:\d+px"/, 'style="left:56px;top:56px"');
	shot(`menu-${name}-off`, style + "<body>" + at, 334, 452);
	shot(`menu-${name}-on`, style + "<body>" + at.replace("class=c ", 'class="c on" '), 334, 452);
});
for (const name of ["drive", "games", "covers", "overlays", "cards"])
	shot("row-" + name, `<!doctype html><style>*{margin:0}body{overflow:hidden}img{position:absolute;left:8px;top:8px;width:68px;height:68px;filter:drop-shadow(0 3px 3px #02141e99)}</style><img src="HERE/${name}.png">`, 84, 84);
for (const b of buttons)
	shot("button-" + b[0], '<!doctype html><style>@font-face{font-family:F;src:url("FONT")}*{margin:0}body{overflow:hidden;font-family:F}svg{display:block}</style>' + svg(b), b[1], 40);
while (all.length) await Promise.all(all.splice(0, 4).map((a) => draw(...a)));

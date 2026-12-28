// Draws the pictures of the menu and of Settings: takes the emblems out of the three Apps' icons (without logo, arrow and lettering) and
// lays them out on the 1280x720 screen. Usage: node make.mjs <mods folder> <temporary folder>
import fs from "node:fs"; import path from "node:path"; import { execFileSync } from "node:child_process";
import { pathToFileURL, fileURLToPath } from "node:url";
const mods = path.resolve(process.argv[2]), tmp = path.resolve(process.argv[3]);
const here = path.dirname(fileURLToPath(import.meta.url)), url = (p) => pathToFileURL(p).href;
const EDGE = "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe";
fs.mkdirSync(tmp, { recursive: true });

function shot(html, png, w, h, scale) {
	fs.rmSync(png, { force: true });
	execFileSync(EDGE, ["--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files",
		`--user-data-dir=${path.join(tmp, "edge")}`, `--force-device-scale-factor=${scale}`, `--window-size=${w},${h}`,
		"--default-background-color=00000000", `--screenshot=${png}`, url(html)], { stdio: "ignore", timeout: 90000 });
	if (!fs.existsSync(png)) throw new Error("no picture: " + png);
}

// a drawing of its own, 256x256
function drawing(name, svg) {
	const page = path.join(tmp, name + ".html");
	fs.writeFileSync(page, "<!doctype html><meta charset=utf-8><style>*{margin:0}body{overflow:hidden}svg{width:256px;height:256px;display:block}</style>" + svg);
	shot(page, path.join(here, name + ".png"), 256, 256, 4);
}

// the gear of Settings: the console's grey, turned and as thick as the memory card
function gear() {
	const teeth = 8, p = [], at = (r, a) => (r * Math.cos(a)).toFixed(2) + " " + (r * Math.sin(a)).toFixed(2);
	for (let i = 0; i < teeth; i++) {
		const a = (i / teeth) * 2 * Math.PI, w = Math.PI / teeth;
		p.push(at(74, a - w * .62), at(98, a - w * .40), at(98, a + w * .40), at(74, a + w * .62));
	}
	const hole = (r) => `M${r} 0A${r} ${r} 0 1 0 ${-r} 0A${r} ${r} 0 1 0 ${r} 0Z`;
	const d = "M" + p.join("L") + "Z" + hole(33);
	let side = "";
	for (let i = 20; i > 0; i--)
		side += `<use href="#g" fill="${i > 19 ? "#6d6f78" : i > 9 ? "#858690" : "#9a9ba4"}" stroke="${i > 19 ? "#6d6f78" : i > 9 ? "#858690" : "#9a9ba4"}" transform="translate(${(i * .55).toFixed(2)} ${(i * .95).toFixed(2)})"/>`;
	return `<svg viewBox="-112 -106 236 236"><defs><path id=g fill-rule=evenodd stroke-width=8 stroke-linejoin=round d="${d}"/>
<linearGradient id=f x1=0 y1=0 x2=.7 y2=1><stop offset=0 stop-color="#e4e5ea"/><stop offset=.5 stop-color="#c9cad1"/><stop offset=1 stop-color="#adaeb7"/></linearGradient>
<linearGradient id=in x1=0 y1=0 x2=.7 y2=1><stop offset=0 stop-color="#b2b3bb"/><stop offset=1 stop-color="#d6d7dd"/></linearGradient></defs>
<g transform="matrix(.98 .17 -.20 .93 0 0)">${side}<use href="#g" fill="#f0f1f5" stroke="#f0f1f5"/><use href="#g" fill="url(#f)" stroke="url(#f)" transform="translate(.8 1.2) scale(.985)"/>
<circle r=62 fill="none" stroke="#8d8e98" stroke-width=1.6 /><circle r=60.6 fill="none" stroke="#f2f3f6" stroke-width=1.2 opacity=.8 />
<circle r=43 fill="none" stroke="url(#in)" stroke-width=9 /><circle r=47.500 fill="none" stroke="#8d8e98" stroke-width=1.2 /></g></svg>`;
}

function emblem(name, app, file) {
	const src = path.join(mods, app, "app", app, "src/icon", file), s = fs.readFileSync(src, "utf8");
	const svg = s.slice(s.indexOf("<svg"), s.indexOf("</svg>")), cut = svg.indexOf("</defs>") + 7;
	const shadow = '<g filter="url(#sh)">', logo = shadow + '<g transform="translate(69 -8.500) scale(.197)">';
	const from = svg.indexOf(shadow, cut), to = svg.indexOf(logo);
	if (from < 0 || to <= from) throw new Error("emblem not found: " + file);
	const body = "<g id=emblem>" + svg.slice(from + shadow.length, to);	// the menu gives the shadow
	const page = path.join(tmp, name + ".html");
	// no <base>: it would break the url(#...) of the gradients
	fs.writeFileSync(page, `<!doctype html><meta charset=utf-8><style>*{margin:0}body{overflow:hidden}svg{width:256px;height:256px;display:block}</style>`
		+ (svg.slice(0, cut) + body).replace("../../no-cover.png", url(path.join(mods, "g-drive-covers/app/g-drive-covers/no-cover.png")))
		+ `</svg><script>var b=document.getElementById("emblem").getBBox();document.querySelector("svg").setAttribute("viewBox",[b.x-1,b.y-1,b.width+2,b.height+2].join(" "))</script>`);
	shot(page, path.join(here, name + ".png"), 256, 256, 4);
}

emblem("games", "g-drive-downloader", "gdrive.html");
emblem("covers", "g-drive-covers", "covers.html");
emblem("cards", "g-drive-cards", "cards.html");
drawing("gear", gear());	// overlays.png: overlays.mjs
{	// the Drive logo, from the App's icon
	const s = fs.readFileSync(path.join(mods, "g-drive-downloader/app/g-drive-downloader/src/icon/gdrive.html"), "utf8");
	const from = s.indexOf('<g transform="translate(69 -8.500) scale(.197)">'), to = s.indexOf("</g></g>", from);
	drawing("drive", s.slice(s.indexOf("<svg"), s.indexOf("</defs>") + 7).replace('viewBox="0 0 256 219"', 'viewBox="93 1.300 72 72"') + s.slice(from, to) + "</g></svg>");
}
const menu = fs.readFileSync(path.join(here, "menu.html"), "utf8")
	.replaceAll("FONT", url(path.join(mods, "g-drive-downloader/app/g-drive-downloader/font.ttf"))).replaceAll("HERE", url(here));
["games", "cards", "covers", "overlays", "settings"].forEach((name, n) => {
	const page = path.join(tmp, `menu${n}.html`);
	fs.writeFileSync(page, menu.replace("data-sel=0", "data-sel=" + n));
	shot(page, path.join(here, `menu-${name}.png`), 1280, 720, 1);
});
const set = path.join(tmp, "settings.html");
fs.writeFileSync(set, fs.readFileSync(path.join(here, "settings.html"), "utf8")
	.replaceAll("FONT", url(path.join(mods, "g-drive-downloader/app/g-drive-downloader/font.ttf"))).replaceAll("HERE", url(here)));
shot(set, path.join(here, "settings.png"), 1280, 720, 1);

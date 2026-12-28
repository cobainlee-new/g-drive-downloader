// The controller's buttons for the App's bottom line, drawn after the pictures the user gave (dark, glossy, black rim; coloured symbols).
// Drawn at the size they have on the screen, all 40 px high, so that they stay sharp. parts.mjs makes the PNGs from this list.
// The thin light rim is not in the pictures: they are on white, the App's bottom line is nearly black.
const defs = `<defs><linearGradient id=b x1=0 y1=0 x2=0 y2=1><stop offset=0 stop-color="#5d5e62"/><stop offset=.35 stop-color="#3f4043"/><stop offset=1 stop-color="#1d1d1f"/></linearGradient>
<linearGradient id=g x1=0 y1=0 x2=0 y2=1><stop offset=0 stop-color="#fff" stop-opacity=.75 /><stop offset=.4 stop-color="#fff" stop-opacity=0 /></linearGradient></defs>`;
// a button's body: the light rim, the black one, the dark face, the gloss on its upper edge. t: the shape as an SVG element without its end
const body = (t) => `${t} fill="none" stroke="#8d9bb8" stroke-width="4.4" stroke-linejoin="round"/>${t} fill="url(#b)" stroke="#050506" stroke-width="2.6" stroke-linejoin="round"/>${t} fill="none" stroke="url(#g)" stroke-width="1" stroke-linejoin="round"/>`;
const word = (s, x, y, px, fill = "#e3e5ea") => `<text x="${x}" y="${y}" font-size="${px}" text-anchor="middle" fill="${fill}" stroke="${fill}" stroke-width=".55">${s}</text>`;
const round = (symbol) => body(`<circle cx="19" cy="20" r="15.6"`) + symbol;
const sym = (d, c) => `<path d="${d}" fill="none" stroke="${c}" stroke-width="2.7" stroke-linecap="round" stroke-linejoin="miter"/>`;
const l1 = `<path d="M12 9.5H42Q50.5 9.5 50.5 19V25.5Q50.5 31.5 44.5 31.5H9.5Q3.5 31.5 3.5 25.5V19Q3.5 9.5 12 9.5Z"`;
const l2 = `<path d="M14.5 5.5H31.5Q37 5.5 38.6 11L42.4 27.5Q43.8 34.5 37 34.5H9Q2.2 34.5 3.6 27.5L7.4 11Q9 5.5 14.5 5.5Z"`;
export const buttons = [
	["cross", 38, round(sym("M13 14L25 26M25 14L13 26", "#8fabff"))],
	["circle", 38, round(`<circle cx="19" cy="20" r="7.4" fill="none" stroke="#ff5b6b" stroke-width="2.7"/>`)],
	["square", 38, round(sym("M12.6 13.6H25.4V26.4H12.6Z", "#d485ee"))],
	["triangle", 38, round(sym("M19 11.6L26.6 24.6H11.4Z", "#35d0ac"))],
	["l1", 54, body(l1) + word("L1", 27, 26.3, 16)], ["r1", 54, body(l1) + word("R1", 27, 26.3, 16)],
	["l2", 46, body(l2) + word("L2", 23, 26.8, 17)], ["r2", 46, body(l2) + word("R2", 23, 26.8, 17)],
	["select", 54, body(`<rect x="9.5" y="5" width="35" height="14.5" rx="5"`) + word("SELECT", 27, 36, 13.5, "#c3c8d4")],
	["start", 48, body(`<path d="M15.8 4.2Q15.8 2.4 17.6 3.2L34 11Q36 12 34 13L17.6 20.8Q15.8 21.6 15.8 19.8Z"`) + word("START", 24, 36, 13.5, "#c3c8d4")],
];
export const svg = ([, w, s], k = 1) => `<svg xmlns="http://www.w3.org/2000/svg" width="${w * k}" height="${40 * k}" viewBox="0 0 ${w} 40">${defs}${s}</svg>`;

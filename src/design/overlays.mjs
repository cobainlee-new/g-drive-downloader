// Draws overlays.png, the emblem of Overlays, from overlays.html. Usage: node overlays.mjs <temporary folder>
import path from "node:path"; import { execFileSync } from "node:child_process"; import { pathToFileURL, fileURLToPath } from "node:url";
const here = path.dirname(fileURLToPath(import.meta.url)), tmp = path.resolve(process.argv[2]);
execFileSync("C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe", ["--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", `--user-data-dir=${path.join(tmp, "edge-emblem")}`,
	"--force-device-scale-factor=4", "--window-size=256,256", "--default-background-color=00000000", `--screenshot=${path.join(here, "overlays.png")}`, pathToFileURL(path.join(here, "overlays.html")).href], { stdio: "ignore", timeout: 60000 });

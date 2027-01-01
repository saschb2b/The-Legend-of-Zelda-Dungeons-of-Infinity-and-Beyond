// A local OBS Browser source. A plain script beside the page also works from file: without a server or cross-origin permissions.
#pragma once

namespace beyond {

constexpr char kStreamPage[] = R"OBS(<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Dungeons of Infinity and Beyond</title>
<style>
*{box-sizing:border-box}
body{margin:0;color:#fff4df;font:500 min(6.3vw,3.8vh)/1.2 system-ui,sans-serif}
main{width:100vw;height:100vh;overflow:hidden;text-align:center;padding:5vw;display:flex;flex-direction:column;
 justify-content:space-evenly;gap:.45em;overflow-wrap:anywhere;position:relative;background:#b18b52;
 clip-path:polygon(3vw 0,97vw 0,100% 3vw,100% calc(100% - 3vw),97vw 100%,3vw 100%,0 calc(100% - 3vw),0 3vw)}
main:before{content:"";position:absolute;inset:2px;clip-path:inherit;z-index:-1;
 background:repeating-linear-gradient(45deg,transparent 0 3vw,#ffe1b109 3vw calc(3vw + 1px)),
 repeating-linear-gradient(-45deg,transparent 0 3vw,#ffe1b109 3vw calc(3vw + 1px)),radial-gradient(ellipse at top,#252235,#100d18 85%)}
[hidden],div:empty{display:none}
header{color:#ecc888;font:small-caps .87em/1.15 Georgia,serif;text-shadow:0 2px 6px #000}
strong{font-size:1.35em;font-weight:normal;display:block}
#floor,#deepest{color:#ffda8b;font-size:.95em}
#location{font:1.58em/1.1 Georgia,serif;margin-top:.15em;text-shadow:0 2px 6px #000}
#path{font-weight:550}
#challenges{color:#ede2ce;font-size:.9em;white-space:pre-line;margin-top:.36em}
#best{font-variant-numeric:tabular-nums;color:#ffda8b;margin-top:.26em}
hr{width:85%;height:2px;flex:none;border:0;margin:0 auto;overflow:visible;background:linear-gradient(90deg,transparent,#cca96a,transparent)}
hr:after{content:"";display:block;width:.34em;height:.34em;background:#f9d487;margin:auto;transform:translateY(-42%) rotate(45deg)}
</style>
<main hidden>
<header>Dungeons of<strong>Infinity and Beyond</strong></header><hr>
<section><div id="floor"></div><div id="location" dir="auto"></div></section>
<section><div id="path" dir="auto"></div><div id="challenges" dir="auto"></div></section>
<hr>
<section><div id="attempt" dir="auto"></div><div id="deepest" dir="auto"></div></section>
<section><div id="bosses" dir="auto"></div><div id="best" dir="auto"></div></section>
</main>
<script>
const panel = document.querySelector("main"), fields = panel.querySelectorAll("div"), decoder = new TextDecoder();
let previous;
function fit() {
    panel.style.fontSize = "";
    let size = parseFloat(getComputedStyle(panel).fontSize);
    while (panel.scrollHeight > panel.clientHeight && size > 1) panel.style.fontSize = (size *= .94) + "px";
}
function show(lines) {
    const key = lines.join(".");
    if (key === previous) return;
    previous = key;
    panel.hidden = !lines[1];
    fields.forEach((field, i) => field.textContent = decoder.decode(Uint8Array.from(atob(lines[i]), c => c.charCodeAt(0))));
    if (!panel.hidden) fit();
}
function read() {
    const script = document.createElement("script");
    script.src = "run.js?" + Date.now();
    script.onload = script.onerror = () => { script.remove(); setTimeout(read, 700); };
    document.head.appendChild(script);
}
window.addEventListener("resize", fit);
read();
</script>
)OBS";

}  // namespace beyond

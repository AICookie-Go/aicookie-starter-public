const screen = document.querySelector("#screen");
const count = document.querySelector("#count");
const message = document.querySelector("#message");
const version = document.querySelector("#version");
let game = null;
let running = "";
let loading = false;
let updateError = "";

function render() {
    count.textContent = game.get_count();
    screen.style.backgroundColor = game.get_color() ? "#edebe2" : "#f5f4ee";
}

async function refresh() {
    if (loading) return;
    loading = true;
    try {
        const response = await fetch("version.json", {cache: "no-store"});
        if (!response.ok) throw Error("版本信息不可用");
        const next = await response.json();
        if (next.sha256 !== running) {
            const wasm = await fetch("counter.wasm?v=" + next.sha256, {cache: "no-store"});
            if (!wasm.ok) throw Error("加载玩法失败");
            const bytes = await wasm.arrayBuffer();
            const digest = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)),
                byte => byte.toString(16).padStart(2, "0")).join("");
            if (digest !== next.sha256) throw Error("版本在更新，请稍候");
            const result = await WebAssembly.instantiate(bytes);
            game = result.instance.exports;
            game.reset();
            running = next.sha256;
            version.textContent = running.slice(0, 12);
            render();
            message.textContent = "玩法已就绪";
        }
        if (next.error) message.textContent = "更新失败，保留当前版本 · " + next.error;
        else if (updateError) message.textContent = "玩法已就绪";
        updateError = next.error || "";
    } catch (error) {
        message.textContent = String(error.message || error);
    } finally {
        loading = false;
    }
}

function press(key) {
    if (!game) return;
    game.press(key);
    render();
    message.textContent = "按键 " + ["A", "B", "AUX"][key] + " · 当前分数 " + game.get_count();
}
document.querySelectorAll("[data-key]").forEach(button => button.addEventListener("click", () => press(Number(button.dataset.key))));
document.addEventListener("keydown", event => {
    if (event.repeat) return;
    const key = {a: 0, b: 1, x: 2}[event.key.toLowerCase()];
    if (key !== undefined) {
        event.preventDefault();
        press(key);
    }
});
await refresh();
setInterval(refresh, 350);

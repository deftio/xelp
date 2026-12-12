const keyBytes = new Map([
    ["Enter", "\r"], ["Backspace", "\x7f"], ["Delete", "\x1b[3~"], ["Escape", "\x1b"],
    ["ArrowUp", "\x1b[A"], ["ArrowDown", "\x1b[B"], ["ArrowRight", "\x1b[C"],
    ["ArrowLeft", "\x1b[D"], ["Home", "\x1b[H"], ["End", "\x1b[F"],
    ["PageUp", "\x1b[5~"], ["PageDown", "\x1b[6~"],
]);

const bitwrench = globalThis.bw;
const input = document.getElementById("terminal-input");
const screen = document.getElementById("terminal-screen");
const display = screen.querySelector("pre");
const cell = screen.querySelector(".demo-cell");
const before = document.getElementById("screen-before");
const cursor = document.getElementById("screen-cursor");
const after = document.getElementById("screen-after");
const status = document.getElementById("terminal-status");
const reset = document.getElementById("reset-console");
const modeLabel = document.getElementById("console-mode");
const toggleKey = document.getElementById("toggle-led-key");
const returnCli = document.getElementById("return-cli");
const adc = document.getElementById("adc-input");
const adcValue = document.getElementById("adc-value");
const led = document.getElementById("board-led");
const ledStatus = document.getElementById("led-status");
const terminalKeys = document.getElementById("terminal-keys");

const lines = [];
const screenRows = Number(getComputedStyle(screen).getPropertyValue("--terminal-rows"));
let line = "";
let column = 0;
let scrollback = 0;
let scrollbackLimit = 0;
let wheelPixels = 0;

// Render only the display bytes used by xelp's single-row editor.
// xelp owns the draft, cursor decisions, command dispatch and history.
function putByte(byte) {
    if (byte === 10) {
        if (lines.length === 200) lines.shift();
        lines.push(line);
        line = "";
        column = 0;
    } else if (byte === 13) {
        column = 0;
    } else if (byte === 8) {
        column = Math.max(0, column - 1);
    } else if (byte === 9) {
        column += 8 - column % 8;
        line = line.padEnd(column, " ");
    } else if (byte >= 32 && byte <= 126) {
        line = line.slice(0, column) + String.fromCharCode(byte) + line.slice(column + 1);
        column += 1;
    }
}

function appendRows(rows, text, columns) {
    for (let start = 0; start < Math.max(1, text.length); start += columns) {
        rows.push(text.slice(start, start + columns));
    }
}

function drawScreen() {
    const cellWidth = cell.getBoundingClientRect().width;
    const columns = Math.max(1, Math.floor(display.getBoundingClientRect().width / (cellWidth || 1)));
    const rows = [];
    for (const savedLine of lines) appendRows(rows, savedLine, columns);
    const cursorRow = rows.length + Math.floor(column / columns);
    const cursorColumn = column % columns;
    appendRows(rows, line.padEnd(column + 1, " "), columns);

    scrollbackLimit = Math.max(0, rows.length - screenRows);
    scrollback = Math.min(scrollback, scrollbackLimit);
    const firstRow = scrollbackLimit - scrollback;
    const visible = rows.slice(firstRow, firstRow + screenRows);
    const caret = cursorRow - firstRow;
    cursor.hidden = scrollback !== 0 || caret < 0 || caret >= visible.length;
    if (cursor.hidden) {
        before.textContent = visible.join("\n");
        after.textContent = "";
        return;
    }

    const currentRow = visible[caret];
    before.textContent = [...visible.slice(0, caret), currentRow.slice(0, cursorColumn)].join("\n");
    cursor.textContent = currentRow[cursorColumn];
    after.textContent = [currentRow.slice(cursorColumn + 1), ...visible.slice(caret + 1)].join("\n");
}

function scrollRows(delta) {
    scrollback = Math.max(0, scrollback + delta);
    drawScreen();
}

function focusTerminal() {
    input.focus({ preventScroll: true });
}

function showLed(red, green, blue, blinkMs) {
    const on = red !== 0 || green !== 0 || blue !== 0;
    led.style.setProperty("--led-color", `rgb(${red}, ${green}, ${blue})`);
    led.style.setProperty("--blink-period", `${blinkMs * 2}ms`);
    led.classList.toggle("lit", on);
    led.classList.toggle("blinking", on && blinkMs > 0);
    ledStatus.value = on ? `RGB ${red}, ${green}, ${blue}${blinkMs ? ` · ${blinkMs} ms blink` : ""}` : "Off";
}

adc.addEventListener("input", () => { adcValue.value = adc.value; });

async function startConsole() {
    const response = await fetch(new URL("console.wasm", import.meta.url));
    if (!response.ok) throw new Error(`WASM download returned HTTP ${response.status}`);
    const { instance } = await WebAssembly.instantiate(await response.arrayBuffer(), {
        env: {
            board_putc: putByte,
            board_led: showLed,
            board_adc: () => adc.valueAsNumber,
            board_mode: mode => { modeLabel.value = ["CLI", "KEY", "THR"][mode]; },
        },
    });
    const { demo_reset, demo_input } = instance.exports;

    function send(bytes) {
        scrollback = wheelPixels = 0;
        for (const char of bytes) demo_input(char.charCodeAt(0));
        drawScreen();
    }

    function sendText(text) {
        // The demo uses the same printable ASCII cells as the core editor.
        send(text.replace(/[^\x20-\x7e\r\n]/g, ""));
    }

    function resetConsole() {
        lines.length = 0;
        line = "";
        column = 0;
        scrollback = wheelPixels = 0;
        demo_reset();
        if (lines.length === 1 && lines[0] === "") lines.length = 0;
        drawScreen();
    }

    resetConsole();
    new ResizeObserver(drawScreen).observe(screen);
    status.textContent = `Click the ${screenRows}-row terminal to type. Scroll with the wheel or Shift+Page Up / Down.`;
    input.disabled = false;
    reset.disabled = false;
    toggleKey.disabled = false;
    returnCli.disabled = false;

    screen.addEventListener("click", () => {
        const selection = window.getSelection();
        if (selection.isCollapsed || !screen.contains(selection.anchorNode)) focusTerminal();
    });

    screen.addEventListener("wheel", event => {
        if (!scrollbackLimit || !event.deltaY || event.ctrlKey) return;
        event.preventDefault();
        const rowHeight = cell.getBoundingClientRect().height;
        const unit = event.deltaMode === 2 ? screenRows * rowHeight : event.deltaMode === 1 ? rowHeight : 1;
        wheelPixels += event.deltaY * unit;
        const rows = Math.trunc(wheelPixels / rowHeight);
        wheelPixels -= rows * rowHeight;
        if (rows) scrollRows(-rows);
    }, { passive: false });

    input.addEventListener("keydown", event => {
        if (event.isComposing || event.metaKey || event.altKey) return;
        if (event.shiftKey && (event.key === "PageUp" || event.key === "PageDown")) {
            event.preventDefault();
            scrollRows(event.key === "PageUp" ? screenRows : -screenRows);
            return;
        }
        const lower = event.key.toLowerCase();
        const ctrl = { p: "\x10", u: "\x15" };
        const bytes = event.ctrlKey ? ctrl[lower] : keyBytes.get(event.key);
        if (!bytes) return;
        event.preventDefault();
        send(bytes);
    });

    input.addEventListener("input", event => {
        if (event.isComposing) return;
        if (event.inputType === "deleteContentBackward") send("\x7f");
        else if (event.inputType === "deleteContentForward") send("\x1b[3~");
        else sendText(input.value);
        input.value = "";
    });

    input.addEventListener("paste", event => {
        event.preventDefault();
        sendText(event.clipboardData.getData("text"));
    });

    const controls = [
        ["ArrowUp", "↑", "Recall previous command"], ["ArrowDown", "↓", "Recall next command"],
        ["ArrowLeft", "←", "Move cursor left"], ["ArrowRight", "→", "Move cursor right"],
        ["Backspace", "Backspace", "Backspace"], ["Enter", "Enter", "Enter"],
        ["Older", "Older", "Scroll to older output"], ["Newer", "Newer", "Scroll to newer output"],
    ];
    bitwrench.DOM(terminalKeys, controls.map(([key, text, label]) => bitwrench.html(
        ["button", { type: "button", "data-key": key, "aria-label": label }, text]
    )).join(""));
    terminalKeys.addEventListener("click", event => {
        const key = event.target.dataset.key;
        if (!key) return;
        if (key === "Older" || key === "Newer") scrollRows(key === "Older" ? screenRows : -screenRows);
        else send(keyBytes.get(key));
        focusTerminal();
    });
    reset.addEventListener("click", () => { resetConsole(); focusTerminal(); });
    toggleKey.addEventListener("click", () => { send("\x1bl"); focusTerminal(); });
    returnCli.addEventListener("click", () => { send("\x10"); focusTerminal(); });
}

startConsole().catch(error => {
    status.textContent = "The live console could not load. The source and example commands are below.";
    console.error(error);
});

const sourceControls = document.querySelector(".demo-source-controls");
const tabs = [...sourceControls.querySelectorAll('[role="tab"]')];
const copyStatus = document.getElementById("copy-status");
let currentSource;

function selectSource(selected) {
    for (const tab of tabs) {
        const active = tab === selected;
        const panel = document.getElementById(tab.getAttribute("aria-controls"));
        tab.setAttribute("aria-selected", String(active));
        bitwrench.DOMClass(tab, "bw-tab-active", active ? "bw-tab-active" : "");
        tab.tabIndex = active ? 0 : -1;
        panel.hidden = !active;
        panel.setAttribute("role", "tabpanel");
        panel.setAttribute("aria-labelledby", tab.id);
        if (active) currentSource = panel.querySelector("code");
    }
    copyStatus.textContent = "";
}

for (const [index, tab] of tabs.entries()) {
    tab.addEventListener("click", () => selectSource(tab));
    tab.addEventListener("keydown", event => {
        const targets = { ArrowLeft: 1 - index, ArrowRight: 1 - index, Home: 0, End: 1 };
        const target = tabs[targets[event.key]];
        if (!target) return;
        event.preventDefault();
        selectSource(target);
        target.focus();
    });
}

document.getElementById("copy-source").addEventListener("click", async () => {
    try {
        await navigator.clipboard.writeText(currentSource.textContent);
        copyStatus.textContent = "Copied.";
    } catch {
        const range = document.createRange();
        range.selectNodeContents(currentSource);
        window.getSelection().removeAllRanges();
        window.getSelection().addRange(range);
        copyStatus.textContent = "Source selected. Use your browser’s copy shortcut.";
    }
});

selectSource(tabs[0]);
sourceControls.hidden = false;

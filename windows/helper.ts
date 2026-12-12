// Copy helper for Exile Ledger (Windows).
//
// When you press Ctrl+C over an item, the game puts the item's text on the
// clipboard. Windows counts clipboard changes; this helper watches that count
// and, only if Path of Exile 2 is the focused window, reads the clipboard once
// and passes it to the local server. Anything that isn't an item is dropped.
//
// It never presses keys, and never reads the screen, the game's memory or the
// game's files. The Windows functions listed below are all it calls.
//
//   helper.ts running|open|watch <data folder> <port>

const [mode, dataDir, portArg] = Deno.args;
const port = Number(portArg);
const GAME = "Path of Exile 2"; // the window's exact title
const MAX_TEXT = 16 * 1024;
const QUIET = 300; // ms; ignore other programs re-setting the clipboard after your key press
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

async function listening(): Promise<boolean> {
  try {
    (await Deno.connect({ hostname: "127.0.0.1", port })).close();
    return true;
  } catch {
    return false;
  }
}

async function post(path: string, body = "") {
  const token = (await Deno.readTextFile(`${dataDir}\\helper-token`)).trim();
  const r = await fetch(`http://127.0.0.1:${port}${path}`, {
    method: "POST",
    headers: { authorization: `Bearer ${token}`, "content-type": "text/plain; charset=utf-8" },
    body,
    signal: AbortSignal.timeout(5000),
  });
  return { ok: r.ok, data: await r.json() };
}

const wide = (s: string) => new Uint16Array([...s, "\0"].map((c) => c.charCodeAt(0)));

async function openPage() {
  let code = "";
  for (let i = 0; i < 50 && !code; i++) {
    try {
      const { ok, data } = await post("/api/login-code");
      if (ok && /^[\w-]+$/.test(data.code)) code = data.code;
    } catch { /* still starting */ }
    if (!code) await sleep(200);
  }
  if (!code) {
    console.error("Exile Ledger isn't running.");
    Deno.exit(1);
  }
  const url = `http://127.0.0.1:${port}/login?code=${code}`;
  const shell = Deno.dlopen("shell32.dll", {
    ShellExecuteW: {
      parameters: ["pointer", "buffer", "buffer", "pointer", "pointer", "i32"],
      result: "isize",
    },
  });
  const done = shell.symbols.ShellExecuteW(null, wide("open"), wide(url), null, null, 1);
  // Windows answers with a number above 32 when it worked.
  if (Number(done) <= 32) console.log(`Open this link in your browser within a minute: ${url}`);
}

async function watch() {
  const user = Deno.dlopen("user32.dll", {
    GetForegroundWindow: { parameters: [], result: "pointer" },
    GetWindowTextW: { parameters: ["pointer", "buffer", "i32"], result: "i32" },
    GetClipboardSequenceNumber: { parameters: [], result: "u32" },
    OpenClipboard: { parameters: ["pointer"], result: "i32" },
    GetClipboardData: { parameters: ["u32"], result: "pointer" },
    CloseClipboard: { parameters: [], result: "i32" },
  }).symbols;
  const kernel = Deno.dlopen("kernel32.dll", {
    GlobalLock: { parameters: ["pointer"], result: "pointer" },
    GlobalUnlock: { parameters: ["pointer"], result: "i32" },
    GlobalSize: { parameters: ["pointer"], result: "usize" },
  }).symbols;
  const UNICODE_TEXT = 13;

  const title = new Uint16Array(64);
  const gameFocused = () => {
    const w = user.GetForegroundWindow();
    if (!w) return false;
    const n = user.GetWindowTextW(w, title, title.length);
    return String.fromCharCode(...title.subarray(0, n)) === GAME;
  };

  /** The clipboard's text, or null if it holds something else or is too long. */
  const readOnce = async (): Promise<string | null> => {
    // Another program may hold the clipboard for a moment.
    for (let i = 0; !user.OpenClipboard(null); i++) {
      if (i === 10) return null;
      await sleep(20);
    }
    try {
      const handle = user.GetClipboardData(UNICODE_TEXT);
      const at = handle && kernel.GlobalLock(handle);
      if (!at) return null;
      try {
        const bytes = Number(kernel.GlobalSize(handle));
        if (bytes < 2 || bytes > MAX_TEXT * 2) return null;
        const chars = new Uint16Array(bytes >> 1);
        Deno.UnsafePointerView.copyInto(at, chars);
        const end = chars.indexOf(0);
        return new TextDecoder("utf-16le").decode(chars.subarray(0, end < 0 ? undefined : end));
      } finally {
        kernel.GlobalUnlock(handle);
      }
    } finally {
      user.CloseClipboard();
    }
  };

  console.log("Ready. In game, hover over an item and press Ctrl+C.");
  console.log("Keep this window open while you play. Close it to stop Exile Ledger.");
  let seen = user.GetClipboardSequenceNumber(), last = -QUIET, checked = performance.now();
  while (true) {
    await sleep(60);
    const now = performance.now();
    if (now - checked > 5000) {
      checked = now;
      if (!await listening()) return console.error("Exile Ledger has stopped.");
    }
    const count = user.GetClipboardSequenceNumber();
    if (count === seen) continue;
    seen = count;
    if (now - last < QUIET || !gameFocused()) continue;
    const text = (await readOnce())?.replaceAll("\r\n", "\n");
    last = performance.now();
    seen = user.GetClipboardSequenceNumber();
    if (!text?.startsWith("Item Class: ")) continue;
    try {
      const { ok, data } = await post("/api/item", text);
      console.log(ok ? `Checked: ${data.name}` : `Not added: ${data.error}`);
    } catch {
      console.error("Couldn't reach Exile Ledger.");
    }
  }
}

if (mode === "running") Deno.exit(await listening() ? 0 : 1);
else if (mode === "open") await openPage();
else if (mode === "watch") await watch();
else Deno.exit(2);

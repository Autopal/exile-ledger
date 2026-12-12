// End-to-end check on real Windows, against a running Exile Ledger: a stand-in
// window plays the game, and the real clipboard carries the items.
//   deno run -A tests/windows_smoke.ts <data folder> <port>
const [dataDir, port] = Deno.args;
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
const wide = (s: string) => new Uint16Array([...s, "\0"].map((c) => c.charCodeAt(0)));

const user = Deno.dlopen("user32.dll", {
  CreateWindowExW: {
    parameters: [
      "u32",
      "buffer",
      "buffer",
      "u32",
      "i32",
      "i32",
      "i32",
      "i32",
      "pointer",
      "pointer",
      "pointer",
      "pointer",
    ],
    result: "pointer",
  },
  SetForegroundWindow: { parameters: ["pointer"], result: "i32" },
  GetForegroundWindow: { parameters: [], result: "pointer" },
  SetWindowTextW: { parameters: ["pointer", "buffer"], result: "i32" },
  PeekMessageW: { parameters: ["buffer", "pointer", "u32", "u32", "u32"], result: "i32" },
  DispatchMessageW: { parameters: ["buffer"], result: "isize" },
  OpenClipboard: { parameters: ["pointer"], result: "i32" },
  EmptyClipboard: { parameters: [], result: "i32" },
  SetClipboardData: { parameters: ["u32", "pointer"], result: "pointer" },
  CloseClipboard: { parameters: [], result: "i32" },
}).symbols;
const kernel = Deno.dlopen("kernel32.dll", {
  GlobalAlloc: { parameters: ["u32", "usize"], result: "pointer" },
  GlobalLock: { parameters: ["pointer"], result: "pointer" },
  GlobalUnlock: { parameters: ["pointer"], result: "i32" },
  RtlMoveMemory: { parameters: ["pointer", "buffer", "usize"], result: "void" },
}).symbols;

const VISIBLE_WINDOW = 0x10cf0000;
const win = user.CreateWindowExW(
  8, // on top
  wide("STATIC"),
  wide("Notepad"),
  VISIBLE_WINDOW,
  50,
  50,
  400,
  300,
  null,
  null,
  null,
  null,
);
async function pump(ms: number) {
  const msg = new Uint8Array(64);
  for (const until = Date.now() + ms; Date.now() < until; await sleep(10)) {
    while (user.PeekMessageW(msg, null, 0, 0, 1)) user.DispatchMessageW(msg);
  }
}
async function copy(title: string, text: string) {
  user.SetWindowTextW(win, wide(title));
  user.SetForegroundWindow(win);
  await pump(300);
  const data = wide(text), mem = kernel.GlobalAlloc(2, BigInt(data.byteLength));
  kernel.RtlMoveMemory(kernel.GlobalLock(mem), data, BigInt(data.byteLength));
  kernel.GlobalUnlock(mem);
  while (!user.OpenClipboard(win)) await sleep(10);
  user.EmptyClipboard();
  user.SetClipboardData(13, mem);
  user.CloseClipboard();
  await pump(1200);
}
const names = async () => {
  try {
    const all = JSON.parse(await Deno.readTextFile(`${dataDir}\\ledger.json`)).entries;
    return all.map((e: { item: { name: string } }) => e.item.name).join();
  } catch {
    return "";
  }
};
let failed = false;
function check(what: string, got: unknown, want: unknown) {
  const ok = got === want;
  console.log(ok ? "ok  " : "FAIL", what, ok ? "" : `got "${got}", want "${want}"`);
  failed ||= !ok;
}
const item = (name: string) =>
  `Item Class: Stackable Currency\r\nRarity: Currency\r\n${name}\r\n--------\r\nStack Size: 2/10\r\n--------\r\nx\r\n`;

await copy("Notepad", item("Chaos Orb"));
const front = user.GetForegroundWindow();
check(
  "the stand-in window has focus",
  front && Deno.UnsafePointer.equals(front, win) || false,
  true,
);
check("another program's clipboard is ignored", await names(), "");
await copy("Path of Exile 2", item("Divine Orb"));
check("an item copied in game is added", await names(), "Divine Orb");
await copy("Path of Exile 2", "my secret password");
await copy("Path of Exile", item("Chaos Orb"));
check("other text and other windows are ignored", await names(), "Divine Orb");
await copy("Path of Exile 2", item("Exalted Orb"));
check("a second item lands on top", await names(), "Exalted Orb,Divine Orb");

const base = `http://127.0.0.1:${port}`;
const token = (await Deno.readTextFile(`${dataDir}\\helper-token`)).trim();
const { code } = await (await fetch(`${base}/api/login-code`, {
  method: "POST",
  headers: { authorization: `Bearer ${token}` },
})).json();
const login = await fetch(`${base}/login?code=${code}`, { redirect: "manual" });
const cookie = login.headers.get("set-cookie")?.split(";")[0] ?? "";
await login.body?.cancel();
for (const path of ["/", "/app.js", "/art/hall.png", "/fonts/geist-latin-wght-normal.woff2"]) {
  const r = await fetch(base + path, { headers: { cookie } });
  await r.body?.cancel();
  check(`page file ${path}`, r.status, 200);
}
const locked = await fetch(base + "/");
await locked.body?.cancel();
check("the page is locked without the login", locked.status, 401);
Deno.exit(failed ? 1 : 0);

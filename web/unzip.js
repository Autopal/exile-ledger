// Pulls the .build files out of a zip in the browser. Only what Mobalytics
// style exports need: stored or deflated entries, no encryption.
const MAX_FILE = 512 * 1024;
const MAX_FILES = 20;

async function inflate(bytes) {
  // Fed in small pieces: a browser inflates each piece whole before we can look
  // at the size, so a big one could fill the memory.
  const source = new ReadableStream({
    pull(c) {
      if (!bytes.length) return c.close();
      c.enqueue(bytes.slice(0, 1024));
      bytes = bytes.subarray(1024);
    },
  });
  const reader = source.pipeThrough(new DecompressionStream("deflate-raw")).getReader();
  const parts = [];
  let size = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) return new Blob(parts).text();
    size += value.length;
    if (size > MAX_FILE) {
      await reader.cancel();
      throw new Error("A file in that zip is too large");
    }
    parts.push(value);
  }
}

export async function unzipBuilds(buffer) {
  const v = new DataView(buffer);
  let end = buffer.byteLength - 22;
  while (end >= 0 && v.getUint32(end, true) !== 0x06054b50) end--;
  if (end < 0) throw new Error("That zip can't be read");
  const out = [];
  let at = v.getUint32(end + 16, true);
  for (let i = v.getUint16(end + 10, true); i > 0 && out.length < MAX_FILES; i--) {
    if (v.getUint32(at, true) !== 0x02014b50) throw new Error("That zip can't be read");
    const method = v.getUint16(at + 10, true), size = v.getUint32(at + 20, true);
    const nameLen = v.getUint16(at + 28, true);
    const skip = nameLen + v.getUint16(at + 30, true) + v.getUint16(at + 32, true);
    const local = v.getUint32(at + 42, true);
    const name = new TextDecoder().decode(new Uint8Array(buffer, at + 46, nameLen));
    at += 46 + skip;
    // Macs add "__MACOSX/._name.build" beside each real file.
    if (!/\.build$/i.test(name) || /(^|\/)\._/.test(name)) continue;
    const start = local + 30 + v.getUint16(local + 26, true) + v.getUint16(local + 28, true);
    const data = new Uint8Array(buffer, start, size);
    if (method === 0 && size <= MAX_FILE) out.push({ name, text: new TextDecoder().decode(data) });
    else if (method === 8) out.push({ name, text: await inflate(data) });
    else throw new Error("That zip can't be read");
  }
  return out;
}

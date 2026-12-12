// Maintainer tool: rebuilds data/*.json. Not used at runtime.
//   deno run --allow-net=repoe-fork.github.io,raw.githubusercontent.com --allow-write=data scripts/build-data.ts
const REPOE = "https://repoe-fork.github.io/poe2/base_items.min.json";
const EE2 =
  "https://raw.githubusercontent.com/Kvan7/Exiled-Exchange-2/master/renderer/public/data/en/";

async function text(url: string): Promise<string> {
  const r = await fetch(url, { headers: { "user-agent": "exile-ledger-data-build" } });
  if (!r.ok) throw new Error(`${url}: HTTP ${r.status}`);
  return await r.text();
}

const SKIP =
  /HiddenItem|QuestItem|Microtransaction|Heist|Incubator|Pantheon|InstanceLocal|Uncut\w+_OLD|ConventionTreasure|GiftBox|ArchnemesisMod/;
const EQUIP =
  /^(Body Armour|Helmet|Gloves|Boots|TowerShield|Targe|CrestShield|Buckler|Focus|One Hand \w+|Two Hand \w+|Warstaff|Crossbow|Spear|Bow|Talisman|Ring|Amulet|Dagger|Belt|Flail|Wand|Staff|Sceptre|Claw|UtilityFlask|Quiver|ManaFlask|Jewel|LifeFlask|TowerAugmentation|Relic|Map)$/;

const bases = JSON.parse(await text(REPOE)) as Record<
  string,
  { name: string; item_class: string }
>;
const icons = new Map<string, string>();
for (const line of (await text(EE2 + "items.ndjson")).split("\n")) {
  if (!line.trim()) continue;
  const d = JSON.parse(line);
  if (typeof d.icon === "string" && d.icon.startsWith("https://web.poecdn.com/")) {
    icons.set(d.refName, d.icon);
  }
}

// GGG metadata id -> [name, icon]
const items: Record<string, [string, string]> = {};
// Item class -> trade site category, for matching gear to build slots.
const CATEGORY: Record<string, string> = {
  "Body Armour": "armour.chest",
  "Helmet": "armour.helmet",
  "Gloves": "armour.gloves",
  "Boots": "armour.boots",
  "TowerShield": "armour.shield",
  "Targe": "armour.shield",
  "CrestShield": "armour.shield",
  "Buckler": "armour.buckler",
  "Focus": "armour.focus",
  "Quiver": "armour.quiver",
  "Ring": "accessory.ring",
  "Amulet": "accessory.amulet",
  "Belt": "accessory.belt",
  "Warstaff": "weapon.warstaff",
  "Crossbow": "weapon.crossbow",
  "Spear": "weapon.spear",
  "Bow": "weapon.bow",
  "Talisman": "weapon.talisman",
  "Dagger": "weapon.dagger",
  "Flail": "weapon.flail",
  "Wand": "weapon.wand",
  "Staff": "weapon.staff",
  "Sceptre": "weapon.sceptre",
  "Claw": "weapon.claw",
  "One Hand Axe": "weapon.oneaxe",
  "One Hand Mace": "weapon.onemace",
  "One Hand Sword": "weapon.onesword",
  "Two Hand Axe": "weapon.twoaxe",
  "Two Hand Mace": "weapon.twomace",
  "Two Hand Sword": "weapon.twosword",
  "Jewel": "jewel",
  "UtilityFlask": "flask.charm",
  "LifeFlask": "flask",
  "ManaFlask": "flask",
  "Relic": "sanctum.relic",
  "TowerAugmentation": "map.tablet",
  "Map": "map.waystone",
};
// Bases the game has but RePoE doesn't yet.
const equipment: Record<string, string> = { "Ultra Greatsword": "weapon.twosword" };
for (const [id, b] of Object.entries(bases)) {
  if (!b.name || SKIP.test(b.item_class)) continue;
  if (EQUIP.test(b.item_class)) equipment[b.name] = CATEGORY[b.item_class] ?? "";
  else items[id] = [b.name, icons.get(b.name) ?? ""];
}

const TYPES = ["explicit", "implicit", "fractured", "enchant", "rune", "desecrated", "crafted"];
// Stat text (numbers as #) -> variants. `w` limits a variant to WEAPON, ARMOUR
// or one item category; `ids` lists trade ids by mod type.
type Variant = { w?: string; ids: Record<string, string[]>; n?: 1; v?: number };
const stats: Record<string, Variant[]> = {};

// deno-lint-ignore no-explicit-any
function addStat(d: any, when: string | null, merge: boolean) {
  if (!Array.isArray(d.matchers) || !d.trade?.ids) return;
  const ids: Record<string, string[]> = {};
  for (const t of TYPES) if (d.trade.ids[t]?.length) ids[t] = d.trade.ids[t];
  if (!Object.keys(ids).length) return;
  for (const m of d.matchers) {
    if (typeof m.string !== "string") continue;
    const list = (stats[m.string] ??= []);
    const same = merge && list.find((x) => !x.w);
    if (same) {
      for (const [t, v] of Object.entries(ids)) {
        same.ids[t] = [...new Set([...(same.ids[t] ?? []), ...v])];
      }
      continue;
    }
    list.push({
      ...(when ? { w: when } : {}),
      ids: structuredClone(ids),
      ...(m.negate ? { n: 1 as const } : {}),
      ...(typeof m.value === "number" ? { v: m.value } : {}),
    });
  }
}

for (const line of (await text(EE2 + "stats.ndjson")).split("\n")) {
  if (!line.trim()) continue;
  const d = JSON.parse(line);
  if (!d.resolve) addStat(d, null, false);
  else {
    const select = d.resolve.strat === "select";
    // deno-lint-ignore no-explicit-any
    d.stats.forEach((s: any, i: number) => addStat(s, select ? d.resolve.test[i] : null, !select));
  }
}

await Deno.writeTextFile("data/items.json", JSON.stringify(items));
await Deno.writeTextFile("data/equipment.json", JSON.stringify(equipment));
await Deno.writeTextFile("data/stats.json", JSON.stringify(stats));
console.log(
  `items ${Object.keys(items).length}, equipment ${Object.keys(equipment).length}, stats ${
    Object.keys(stats).length
  }, ` +
    `with icon ${Object.values(items).filter((i) => i[1]).length}`,
);

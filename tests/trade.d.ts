import type { Item, Mod } from "../src/items.ts";
export function tradeUrl(
  item: Item,
  league: string,
  picked: Mod[],
  tolerance: number,
  atLeast: number,
): string;

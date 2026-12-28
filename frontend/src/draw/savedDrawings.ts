// Drawings kept on the lamp: they are its pictures like any other, told apart by the beginning of
// the id.

import { askLamp } from "../ui/lampApi";
import type { Drawing } from "./drawing";
import { readDrawing, writeDrawing } from "./drawingProgram";

const patienceMs = 9000;
const idStart = "drawing-";
const nameless = "Мой рисунок";
const exhibition = { id: "drawings", name: "Наши рисунки", secondsEach: 20 };

export type Headers = () => Record<string, string>;

export type SavedDrawing = { id: string; name: string; updatedAt: string };

export function newDrawingId(now: number): string {
  return `${idStart}${now.toString(36)}`;
}

// A name nobody has: the lamp is asked for a drawing by its name.
export function freeName(name: string, taken: readonly string[]): string {
  const wanted = name || nameless;
  const known = new Set(taken.map((other) => other.toLowerCase()));
  let free = wanted;
  for (let number = 2; known.has(free.toLowerCase()); number += 1) {
    free = `${wanted.replace(/ \d+$/, "")} ${number}`;
  }
  return free;
}

function pathOf(id: string): string {
  return `/api/presets/${encodeURIComponent(id)}`;
}

export async function listPictures(headers: Headers): Promise<SavedDrawing[]> {
  const answer = await askLamp("/api/presets", patienceMs, { headers: headers() });
  const { items = [] } = JSON.parse(answer) as { items?: SavedDrawing[] };
  return items;
}

export async function listDrawings(headers: Headers): Promise<SavedDrawing[]> {
  const pictures = await listPictures(headers);
  return pictures
    .filter(({ id }) => id.startsWith(idStart))
    .sort((one, other) => other.updatedAt.localeCompare(one.updatedAt));
}

// null: the picture is there, but it is not a drawing any more.
export async function loadDrawing(id: string, headers: Headers): Promise<Drawing | null> {
  const answer = await askLamp(pathOf(id), patienceMs, { headers: headers() });
  const { source = "" } = JSON.parse(answer) as { source?: string };
  const drawing = readDrawing(source);
  return drawing && { ...drawing, id };
}

export async function saveDrawing(drawing: Drawing, headers: Headers): Promise<void> {
  const now = new Date().toISOString();
  await askLamp(pathOf(drawing.id), patienceMs, {
    method: "PUT",
    headers: { ...headers(), "Content-Type": "application/json" },
    body: JSON.stringify({
      name: drawing.name,
      source: writeDrawing(drawing),
      createdAt: now,
      updatedAt: now,
      tags: ["drawing"],
    }),
  });
}

export async function showSaved(id: string, headers: Headers): Promise<void> {
  await askLamp(`${pathOf(id)}/activate`, patienceMs, { method: "POST", headers: headers() });
}

// All of them one after another, round and round: an exhibition.
export async function showInTurn(drawings: readonly SavedDrawing[], headers: Headers): Promise<void> {
  const path = `/api/playlists/${exhibition.id}`;
  await askLamp(path, patienceMs, {
    method: "PUT",
    headers: { ...headers(), "Content-Type": "application/json" },
    body: JSON.stringify({
      name: exhibition.name,
      repeat: true,
      entries: drawings.map(({ id }) => ({ presetId: id, durationSec: exhibition.secondsEach, enabled: true })),
    }),
  });
  await askLamp(`${path}/start`, patienceMs, { method: "POST", headers: headers() });
}

export async function removeSaved(id: string, headers: Headers): Promise<void> {
  await askLamp(pathOf(id), patienceMs, { method: "DELETE", headers: headers() });
}

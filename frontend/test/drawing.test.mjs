// The drawing page: what a finger does to the field, the program a drawing becomes, and that the
// lamp has room for it. The pictures the page expects of the lamp are in
// test/test_page_drawings/drawings.json, the firmware checks itself against them;
// `node test/drawing.test.mjs --write` makes them anew.

import assert from "assert";
import { readdirSync, readFileSync, writeFileSync } from "fs";

import * as draw from "../.tmp-tests/draw.mjs";

const { cells, columns, rows } = draw;
const picturesPath = new URL("../../test/test_page_drawings/drawings.json", import.meta.url);

function draws(frame) {
  return Array.from({ length: rows }, (_, row) => [...frame.slice(row * columns, (row + 1) * columns)]);
}

function litCells(frame) {
  return [...frame].flatMap((paint, at) => (paint ? [`${at % columns},${Math.floor(at / columns)}`] : []));
}

const emptyFrame = new Uint8Array(cells);
const brush = { size: 1, copies: 1, mirror: null };

function testALineGoesOverTheSeamOfTheLamp() {
  const frame = draw.drawLine(emptyFrame, { x: 30, y: 2 }, { x: 34, y: 2 }, brush, 3);
  assert.deepStrictEqual(litCells(frame), ["0,2", "1,2", "2,2", "30,2", "31,2"]);
  assert.strictEqual(frame[2 * columns + 31], 3);
  assert.deepStrictEqual(litCells(emptyFrame), [], "the old frame is kept as it was");
}

function testAQuickStrokeHasNoGaps() {
  const frame = draw.drawLine(emptyFrame, { x: 2, y: 0 }, { x: 5, y: 15 }, brush, 1);
  assert.ok(draws(frame).every((line) => line.some(Boolean)));
}

function testABrushPaintsAsWideAsItIs() {
  const at = { x: 0, y: 0 };
  const count = (size) => litCells(draw.drawLine(emptyFrame, at, at, { ...brush, size }, 1)).length;
  assert.strictEqual(count(1), 1);
  assert.strictEqual(count(2), 4);
  assert.strictEqual(count(3), 6, "a third of the brush is above the lamp");
}

function testOneStrokeIsRepeatedRoundTheLampAndInTheMirror() {
  const at = { x: 1, y: 5 };
  const lit = (more) => litCells(draw.drawLine(emptyFrame, at, at, { ...brush, ...more }, 1));
  assert.deepStrictEqual(lit({ copies: 4 }), ["1,5", "9,5", "17,5", "25,5"]);
  assert.deepStrictEqual(lit({ mirror: { left: 0, width: 16 } }), ["1,5", "14,5"]);
  assert.deepStrictEqual(lit({ copies: 2, mirror: { left: 0, width: 16 } }), ["1,5", "14,5", "17,5", "30,5"]);
}

function testPaintIsPouredUpToTheBorder() {
  let frame = draw.drawLine(emptyFrame, { x: 4, y: 0 }, { x: 4, y: 15 }, brush, 1);
  frame = draw.drawLine(frame, { x: 10, y: 0 }, { x: 10, y: 15 }, brush, 1);
  const inside = draw.fillFrom(frame, { x: 6, y: 6 }, brush, 2);
  assert.strictEqual(inside.filter((paint) => paint === 2).length, 5 * rows);
  const around = draw.fillFrom(frame, { x: 20, y: 6 }, brush, 2);
  assert.strictEqual(around.filter((paint) => paint === 2).length, (columns - 7) * rows, "over the seam as well");
  assert.deepStrictEqual(draw.fillFrom(frame, { x: 4, y: 6 }, brush, 1), frame);
}

function testAMovedDrawingGoesRoundAndFallsOffTheEdge() {
  const frame = draw.drawLine(emptyFrame, { x: 31, y: 14 }, { x: 31, y: 15 }, brush, 1);
  assert.deepStrictEqual(litCells(draw.moveBy(frame, 2, 1)), ["1,15"]);
}

function testADrawingOverTheSeamIsStillSmall() {
  const frame = draw.drawLine(emptyFrame, { x: 30, y: 3 }, { x: 33, y: 6 }, brush, 1);
  assert.deepStrictEqual(draw.boxOf([frame]), { left: 30, top: 3, width: 4, height: 4 });
  assert.deepStrictEqual(draw.boxOf([emptyFrame]), { left: 0, top: 0, width: 1, height: 1 });
  assert.deepStrictEqual(draw.boxOf([new Uint8Array(cells).fill(1)]), { left: 0, top: 0, width: 32, height: 16 });
}

function testTheFieldLiesAlongThePhone() {
  assert.deepStrictEqual(draw.roomOn(844, 390), { width: 844, height: 390, isTurned: false });
  assert.deepStrictEqual(draw.roomOn(390, 844), { width: 844, height: 390, isTurned: true });
  // The field is 640 by 320 on the page; on the glass of an upright phone it stands on its side.
  const flat = { left: 100, top: 35, right: 740 };
  assert.deepStrictEqual(draw.placeOn(flat, 100, 35, false), [0, 0]);
  assert.deepStrictEqual(draw.placeOn(flat, 740, 355, false), [640, 320]);
  const turned = { left: 35, top: 100, right: 355 };
  assert.deepStrictEqual(draw.placeOn(turned, 355, 100, true), [0, 0], "the first light is at the top right");
  assert.deepStrictEqual(draw.placeOn(turned, 355, 740, true), [640, 0], "the first row goes down the glass");
  assert.deepStrictEqual(draw.placeOn(turned, 35, 100, true), [0, 320], "the first column goes to the left");
}

function testTheOneThousandAndFirstPaintIsTheClosestOfTheKnown() {
  const many = Array.from({ length: draw.paintsMost }, (_, index) => `#0000${(index * 7).toString(16).padStart(2, "0")}`);
  assert.deepStrictEqual(draw.withPaint(["#ff0000"], "#ff0000"), { paints: ["#ff0000"], paint: 1 });
  assert.strictEqual(draw.withPaint(["#ff0000"], "#00ff00").paint, 2);
  const { paints, paint } = draw.withPaint(many, "#0000fe");
  assert.strictEqual(paints.length, draw.paintsMost);
  assert.strictEqual(paint, draw.paintsMost);
}

function testUndoTakesBackAWholeStroke() {
  let changes = 0;
  const board = new draw.Board({ drawing: draw.makeDrawing(), at: 0 }, () => {
    changes += 1;
  });
  board.begin();
  for (const x of [1, 2, 3]) {
    board.put(draw.withFrame(board.drawing, 0, draw.drawLine(board.frame, { x, y: 1 }, { x, y: 1 }, brush, 1)));
  }
  board.finish();
  board.change(draw.withNextFrame(board.drawing, 0), 1);
  assert.strictEqual(board.at, 1);
  assert.ok(changes >= 4);
  board.undo();
  assert.deepStrictEqual([board.at, board.drawing.frames.length, litCells(board.frame).length], [0, 1, 3]);
  board.undo();
  assert.ok(draw.isEmpty(board.drawing) && !board.canUndo);
  board.redo();
  assert.strictEqual(litCells(board.frame).length, 3);
  board.change(draw.withFrame(board.drawing, 0, emptyFrame));
  assert.ok(!board.canRedo, "what was taken back is gone once something else is drawn");
}

function testTwoDrawingsNeverShareAName() {
  assert.strictEqual(draw.freeName("Рыбка", ["Кот"]), "Рыбка");
  assert.strictEqual(draw.freeName("рыбка", ["Рыбка"]), "рыбка 2");
  assert.strictEqual(draw.freeName("Рыбка 2", ["Рыбка", "Рыбка 2"]), "Рыбка 3");
  assert.strictEqual(draw.freeName("", []), "Мой рисунок");
}

function testAStampIsMadeOfWhatThereIsMostOf() {
  // A red square with a dark eye on it, inside an empty picture.
  const [width, side] = [40, 24];
  const pixels = new Uint8ClampedArray(width * width * 4);
  for (let y = 0; y < side; y += 1) {
    for (let x = 0; x < side; x += 1) {
      const isEye = x >= 6 && x < 12 && y >= 6 && y < 12;
      pixels.set(isEye ? [8, 8, 8, 255] : [250, 40, 40, 255], ((y + 7) * width + x + 9) * 4);
    }
  }
  const stamp = draw.pixelate(pixels, width, 4);
  assert.deepStrictEqual([stamp.width, stamp.height], [4, 4]);
  assert.strictEqual(stamp.colors[5], "#000000");
  assert.strictEqual(stamp.colors.filter((color) => color === "#ff2020").length, 15);
  assert.strictEqual(draw.pixelate(new Uint8ClampedArray(width * width * 4), width, 4), null);
}

function testAWordIsWrittenInLettersOfOneHeight() {
  const everyLetter = [..."АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!?.,:-+="];
  for (const letter of everyLetter) {
    const stamp = draw.writeWord(letter, 1, "#ff2020");
    assert.ok(stamp && draw.canWrite(letter), letter);
    assert.strictEqual(stamp.height, draw.letterHeight, letter);
    assert.strictEqual(stamp.colors.length, stamp.width * stamp.height, letter);
    assert.ok(stamp.colors.includes("#ff2020"), letter);
  }
  assert.deepStrictEqual(draw.writeWord("аня", 1, "#ffffff"), draw.writeWord("АНЯ", 1, "#ffffff"));
  assert.strictEqual(draw.writeWord("АНЯ", 1, "#ffffff").width, 4 + 1 + 4 + 1 + 4);
}

function testAWordHasRoomRoundTheLamp() {
  const large = draw.writeWord("Я", 3, "#ffffff");
  assert.deepStrictEqual([large.width, large.height], [12, 15]);
  assert.strictEqual(draw.writeWord("АНЯ", 3, "#ffffff").height, 10, "twice as large still fits, three times does not");
  assert.strictEqual(draw.writeWord("С ДНЁМ РОЖДЕНИЯ", 3, "#ffffff").width, columns - 1);
  assert.strictEqual(draw.writeWord("  ", 1, "#ffffff"), null);
  assert.strictEqual(draw.writeWord("漢字", 1, "#ffffff"), null);
}

/* ===== THE PROGRAM ===== */

const fishColors = { O: "#ff7a00", W: "#ffffff", K: "#000000" };
const fishLines = [
  "...OO.....",
  "..OOOO..O.",
  ".OWOOOOOO.",
  "OOKOOOOOO.",
  ".OOOOOOOO.",
  "..OOOO..O.",
  "...OO.....",
];

function makeFish(left, top) {
  let drawing = { ...draw.makeDrawing(), name: "Рыбка", pace: 3 };
  fishLines.forEach((line, row) => {
    [...line].forEach((letter, column) => {
      if (letter !== ".") {
        const { paints, paint } = draw.withPaint(drawing.paints, fishColors[letter]);
        const at = { x: left + column, y: top + row };
        drawing = draw.withFrame({ ...drawing, paints }, 0, draw.drawLine(drawing.frames[0], at, at, brush, paint));
      }
    });
  });
  const second = draw.moveBy(drawing.frames[0], 1, 1);
  return { ...drawing, frames: [drawing.frames[0], second] };
}

function testADrawingComesBackFromItsProgram() {
  const fish = { ...makeFish(27, 4), move: "wave", speed: 4, backdrop: "sea" };
  const back = draw.readDrawing(draw.writeDrawing(fish));
  assert.deepStrictEqual({ ...back, paints: [...back.paints] }, { ...fish, paints: [...fish.paints] });
  const spoiled = draw.readDrawing(draw.writeDrawing({ ...fish, name: 'кот "Мурзик"\\\n' }).replace(/\n/g, "\r\n"));
  assert.strictEqual(spoiled.name, "кот Мурзик");
  assert.deepStrictEqual(spoiled.frames, fish.frames, "a program saved on Windows is the same program");
  const blank = draw.readDrawing(draw.writeDrawing({ ...draw.makeDrawing(), backdrop: "night" }));
  assert.ok(draw.isEmpty(blank) && blank.backdrop === "night");
}

function testACleanSheetDoesNotSwitchTheLampOff() {
  const { layers } = draw.sceneOf(draw.makeDrawing());
  assert.strictEqual(layers.length, 1, "a program without layers means that the lamp is off");
  assert.ok(draw.playDrawing(draw.makeDrawing())(1).every((level) => level === 0));
}

function testAPaintNobodyUsesIsNotSent() {
  const fish = makeFish(3, 4);
  const drawing = { ...fish, paints: ["#123456", ...fish.paints], frames: fish.frames.map((frame) => frame.map((paint) => paint && paint + 1)) };
  assert.strictEqual(draw.writeDrawing(drawing), draw.writeDrawing(fish));
}

function testAForeignProgramIsNotADrawing() {
  const demos = new URL("../../resources/demo/", import.meta.url);
  for (const name of readdirSync(demos).filter((file) => file.endsWith(".lux"))) {
    assert.strictEqual(draw.readDrawing(readFileSync(new URL(name, demos), "utf8")), null, name);
  }
  assert.strictEqual(draw.readDrawing("// рисунок {broken}\n"), null);
}

function readLimit(path, pattern) {
  const [, number, times = "1"] = pattern.exec(readFileSync(new URL(`../../include/${path}`, import.meta.url), "utf8")) ?? [];
  assert.ok(Number(number) > 0, `the limit must be read from ${path}`);
  return Number(number) * Number(times);
}

function testTheLargestDrawingFitsIntoTheLamp() {
  const requestMost = readLimit("AppConfig.h", /kMaxProgramRequestBytes = (\d+) \* (\d+);/);
  const cellsMost = readLimit("live/runtime/CompiledProgram.h", /kMaxSpriteCells = (\d+);/);
  const layersMost = readLimit("live/runtime/CompiledProgram.h", /kMaxDrawnLayers = (\d+);/);
  const paints = Array.from({ length: draw.paintsMost }, (_, index) => `#${(0x203040 + index * 4711).toString(16).padStart(6, "0")}`);
  const frame = Uint8Array.from({ length: cells }, (_, at) => (at % draw.paintsMost) + 1);
  const frames = Array.from({ length: draw.framesMost }, () => frame);
  for (const { id: backdrop } of draw.backdrops) {
    const drawing = { ...draw.makeDrawing(), name: "Ы".repeat(40), paints, frames, move: "wave", backdrop, speed: 5, pace: 12 };
    const source = draw.writeDrawing(drawing);
    const now = new Date().toISOString();
    const body = JSON.stringify({ name: drawing.name, source, createdAt: now, updatedAt: now, tags: ["drawing"] });
    assert.ok(Buffer.byteLength(body) <= requestMost, `${backdrop}: ${Buffer.byteLength(body)} bytes`);
    const { sprites, layers } = draw.sceneOf(drawing);
    const points = sprites.reduce((sum, { frames: all }) => sum + all.length * all[0].length * all[0][0].length, 0);
    assert.ok(points <= cellsMost, `${backdrop}: ${points} dots`);
    assert.ok(layers.reduce((sum, { times = 1 }) => sum + times, 0) <= layersMost, backdrop);
  }
}

function testThePageAndTheLampShowTheSame() {
  const { moves, backdrops } = draw;
  const made = moves.map(({ id: move }, index) => {
    const backdrop = backdrops[index % backdrops.length].id;
    const drawing = { ...makeFish(27, 4), name: `${move} ${backdrop}`, move, backdrop, speed: 1 + (index % 5) };
    const t = 2.35 + index * 0.6;
    return { name: drawing.name, source: draw.writeDrawing(drawing), t, frame: Buffer.from(draw.playDrawing(drawing)(t)).toString("hex") };
  });
  assert.ok(moves.length >= backdrops.length, "every backdrop has its turn");
  const text = `[\n${made.map((one) => JSON.stringify(one)).join(",\n")}\n]\n`;
  if (process.argv.includes("--write")) {
    writeFileSync(picturesPath, text);
  }
  const kept = JSON.parse(readFileSync(picturesPath, "utf8"));
  const withoutFrames = (all) => all.map(({ frame, ...rest }) => rest);
  const isStale = "the page draws otherwise than the lamp is checked for: node test/drawing.test.mjs --write";
  assert.deepStrictEqual(withoutFrames(made), withoutFrames(kept), isStale);
  made.forEach(({ frame }, index) => {
    const [now, before] = [Buffer.from(frame, "hex"), Buffer.from(kept[index].frame, "hex")];
    // One browser rounds a sine up where another one rounds it down.
    assert.ok(now.length === before.length && now.every((level, at) => Math.abs(level - before[at]) <= 1), isStale);
  });
}

testALineGoesOverTheSeamOfTheLamp();
testAQuickStrokeHasNoGaps();
testABrushPaintsAsWideAsItIs();
testOneStrokeIsRepeatedRoundTheLampAndInTheMirror();
testPaintIsPouredUpToTheBorder();
testAMovedDrawingGoesRoundAndFallsOffTheEdge();
testADrawingOverTheSeamIsStillSmall();
testTheFieldLiesAlongThePhone();
testTheOneThousandAndFirstPaintIsTheClosestOfTheKnown();
testUndoTakesBackAWholeStroke();
testTwoDrawingsNeverShareAName();
testAStampIsMadeOfWhatThereIsMostOf();
testAWordIsWrittenInLettersOfOneHeight();
testAWordHasRoomRoundTheLamp();
testADrawingComesBackFromItsProgram();
testACleanSheetDoesNotSwitchTheLampOff();
testAPaintNobodyUsesIsNotSent();
testAForeignProgramIsNotADrawing();
testTheLargestDrawingFitsIntoTheLamp();
testThePageAndTheLampShowTheSame();

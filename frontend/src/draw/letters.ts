// Letters five lights high, as wide as each of them needs: a name on the lamp is to be read.

import { columns, type Stamp } from "./drawing";

export const letterHeight = 5;
const space = "...|...|...|...|...";

const cyrillic: Record<string, string> = {
  А: ".##.|#..#|####|#..#|#..#",
  Б: "####|#...|###.|#..#|###.",
  В: "###.|#..#|###.|#..#|###.",
  Г: "###|#..|#..|#..|#..",
  Д: "..##.|.#.#.|.#.#.|#####|#...#",
  Е: "###|#..|##.|#..|###",
  Ж: "#.#.#|#.#.#|.###.|#.#.#|#.#.#",
  З: "###.|...#|.##.|...#|###.",
  И: "#..#|#..#|#.##|##.#|#..#",
  Й: ".##.|#..#|#.##|##.#|#..#",
  К: "#..#|#.#.|##..|#.#.|#..#",
  Л: "..##|.#.#|.#.#|.#.#|#..#",
  М: "#...#|##.##|#.#.#|#...#|#...#",
  Н: "#..#|#..#|####|#..#|#..#",
  О: ".##.|#..#|#..#|#..#|.##.",
  П: "####|#..#|#..#|#..#|#..#",
  Р: "###.|#..#|###.|#...|#...",
  С: ".###|#...|#...|#...|.###",
  Т: "###|.#.|.#.|.#.|.#.",
  У: "#..#|#..#|.###|...#|###.",
  Ф: ".###.|#.#.#|#.#.#|.###.|..#..",
  Х: "#.#|#.#|.#.|#.#|#.#",
  Ц: "#.#.|#.#.|#.#.|####|...#",
  Ч: "#..#|#..#|.###|...#|...#",
  Ш: "#.#.#|#.#.#|#.#.#|#.#.#|#####",
  Щ: "#.#.#.|#.#.#.|#.#.#.|######|.....#",
  Ъ: "##..|.#..|.###|.#.#|.###",
  Ы: "#...#|#...#|###.#|#.#.#|###.#",
  Ь: "#..|#..|###|#.#|###",
  Э: "###.|...#|.###|...#|###.",
  Ю: "#..#.|#.#.#|###.#|#.#.#|#..#.",
  Я: ".###|#..#|.###|.#.#|#..#",
};

const latin: Record<string, string> = {
  D: "###.|#..#|#..#|#..#|###.",
  F: "###|#..|##.|#..|#..",
  G: ".###|#...|#.##|#..#|.###",
  I: "###|.#.|.#.|.#.|###",
  J: "..#|..#|..#|#.#|.#.",
  L: "#..|#..|#..|#..|###",
  N: "#..#|##.#|#.##|#..#|#..#",
  Q: ".##.|#..#|#..#|#.#.|.#.#",
  R: "###.|#..#|###.|#.#.|#..#",
  S: ".###|#...|.##.|...#|###.",
  U: "#..#|#..#|#..#|#..#|.##.",
  V: "#...#|#...#|.#.#.|.#.#.|..#..",
  W: "#...#|#...#|#.#.#|##.##|#...#",
  Y: "#.#|#.#|.#.|.#.|.#.",
  Z: "####|...#|.##.|#...|####",
};

const signs: Record<string, string> = {
  0: ".#.|#.#|#.#|#.#|.#.",
  1: ".#.|##.|.#.|.#.|###",
  2: "##.|..#|.#.|#..|###",
  3: "##.|..#|.#.|..#|##.",
  4: "#.#|#.#|###|..#|..#",
  5: "###|#..|##.|..#|##.",
  6: ".##|#..|###|#.#|###",
  7: "###|..#|.#.|.#.|.#.",
  8: "###|#.#|###|#.#|###",
  9: "###|#.#|###|..#|##.",
  "!": "#|#|#|.|#",
  "?": "##.|..#|.#.|...|.#.",
  ".": ".|.|.|.|#",
  ",": "..|..|..|.#|#.",
  ":": ".|#|.|#|.",
  "-": "...|...|###|...|...",
  "+": "...|.#.|###|.#.|...",
  "=": "...|###|...|###|...",
};

// The same letters under other names.
const twins: Record<string, string> = {
  A: "А",
  B: "В",
  C: "С",
  E: "Е",
  H: "Н",
  K: "К",
  M: "М",
  O: "О",
  P: "Р",
  T: "Т",
  X: "Х",
  Ё: "Е",
};

const letters: Record<string, string> = { ...cyrillic, ...latin, ...signs };

function linesOf(letter: string): string[] {
  const capital = letter.toUpperCase();
  return (letters[twins[capital] ?? capital] ?? space).split("|");
}

export function canWrite(letter: string): boolean {
  const capital = letter.toUpperCase();
  return capital === " " || (twins[capital] ?? capital) in letters;
}

// A word as a stamp, `scale` times larger if there is room for it round the lamp. What does not
// fit even in small letters is left out.
export function writeWord(word: string, scale: number, color: string): Stamp | null {
  const known = [...word.trim()].filter(canWrite);
  if (known.length === 0) {
    return null;
  }
  const lines = Array.from({ length: letterHeight }, (_, row) => known.map((letter) => linesOf(letter)[row]).join("."));
  const room = columns - 1; // The end of the word does not touch its beginning.
  const largest = Math.max(1, Math.min(scale, Math.floor(room / lines[0].length)));
  const width = Math.min(room, lines[0].length * largest);
  const height = letterHeight * largest;
  return {
    width,
    height,
    colors: Array.from({ length: width * height }, (_, index) => {
      const line = lines[Math.floor(Math.floor(index / width) / largest)];
      return line[Math.floor((index % width) / largest)] === "#" ? color : null;
    }),
  };
}

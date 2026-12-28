// Expressions of Lux worked out in the browser by the rules of
// include/live/runtime/ExpressionEval.h: the page shows a picture the way the lamp will.

export type Moment = {
  t: number;
  x: number;
  y: number;
  // The variable of a `for`, whatever its name: the pictures of the page have one loop at a time.
  k: number;
};

export type Expression = (at: Moment) => number;

export const columns = 32;
export const rows = 16;

const latticeMask = 0xffff;

function cornerOfNoise(x: number, y: number, z: number): number {
  let hash =
    (0x9e3779b9 +
      Math.imul(x & latticeMask, 374761393) +
      Math.imul(y & latticeMask, 668265263) +
      Math.imul(z & latticeMask, 2246822519)) |
    0;
  hash = Math.imul(hash ^ (hash >>> 13), 1274126177);
  return ((hash ^ (hash >>> 16)) & 0xffffff) / 0x1000000;
}

function mix(from: number, to: number, share: number): number {
  return from + (to - from) * share;
}

function clamp(value: number, low: number, high: number): number {
  return value < low ? low : value > high ? high : value;
}

function fract(value: number): number {
  return value - Math.floor(value);
}

function smoothstep(from: number, to: number, value: number): number {
  if (from === to) {
    return value < from ? 0 : 1;
  }
  const share = clamp((value - from) / (to - from), 0, 1);
  return share * share * (3 - 2 * share);
}

function noise(x: number, y = 0, z = 0): number {
  const [column, row, slice] = [Math.floor(x), Math.floor(y), Math.floor(z)];
  const across = smoothstep(0, 1, x - column);
  const down = smoothstep(0, 1, y - row);
  const layer = (depth: number): number => {
    const top = mix(cornerOfNoise(column, row, depth), cornerOfNoise(column + 1, row, depth), across);
    const bottom = mix(cornerOfNoise(column, row + 1, depth), cornerOfNoise(column + 1, row + 1, depth), across);
    return mix(top, bottom, down);
  };
  return mix(layer(slice), layer(slice + 1), smoothstep(0, 1, z - slice));
}

function distance(x1: number, y1: number, x2: number, y2: number): number {
  const across = Math.abs(x1 - x2) % columns;
  return Math.hypot(Math.min(across, columns - across), y1 - y2);
}

const functions: Record<string, (...values: number[]) => number> = {
  sin: Math.sin,
  cos: Math.cos,
  abs: Math.abs,
  min: Math.min,
  max: Math.max,
  clamp,
  mix,
  lerp: mix,
  smoothstep,
  ease: (value) => smoothstep(0, 1, value),
  floor: Math.floor,
  fract,
  sqrt: (value) => Math.sqrt(Math.max(0, value)),
  pow: (base, power) => (base <= 0 ? 0 : Math.pow(base, power)),
  fmod: (value, by) => (by === 0 ? 0 : value % by),
  step: (edge, value) => (value >= edge ? 1 : 0),
  tri: (value) => 1 - Math.abs(2 * fract(value) - 1),
  noise,
  dist: distance,
  if: (condition, yes, no) => (condition !== 0 ? yes : no),
};

const names: Record<string, Expression> = {
  t: ({ t }) => t,
  x: ({ x }) => x,
  y: ({ y }) => y,
  k: ({ k }) => k,
  nx: ({ x }) => x / columns,
  ny: ({ y }) => y / (rows - 1),
  w: () => columns,
  h: () => rows,
  pi: () => Math.PI,
};

// From the loosest to the tightest.
const operators: Array<Record<string, (left: number, right: number) => number>> = [
  { "||": (left, right) => (left !== 0 || right !== 0 ? 1 : 0) },
  { "&&": (left, right) => (left !== 0 && right !== 0 ? 1 : 0) },
  { "==": (left, right) => (left === right ? 1 : 0), "!=": (left, right) => (left !== right ? 1 : 0) },
  {
    "<": (left, right) => (left < right ? 1 : 0),
    "<=": (left, right) => (left <= right ? 1 : 0),
    ">": (left, right) => (left > right ? 1 : 0),
    ">=": (left, right) => (left >= right ? 1 : 0),
  },
  { "+": (left, right) => left + right, "-": (left, right) => left - right },
  {
    "*": (left, right) => left * right,
    "/": (left, right) => (right === 0 ? 0 : left / right),
    "%": (left, right) => (right === 0 ? 0 : left % right),
  },
];

class Reader {
  private readonly tokens: string[];
  private at = 0;

  constructor(private readonly text: string) {
    this.tokens = text.match(/\d+(?:\.\d+)?|[a-z]\w*|[<>=!]=|&&|\|\||\S/g) ?? [];
  }

  read(): Expression {
    const expression = this.readFrom(0);
    if (this.at < this.tokens.length) {
      this.refuse();
    }
    return expression;
  }

  private readFrom(level: number): Expression {
    if (level === operators.length) {
      return this.readOne();
    }
    let left = this.readFrom(level + 1);
    for (let work = operators[level][this.tokens[this.at]]; work; work = operators[level][this.tokens[this.at]]) {
      this.at += 1;
      const [before, after, apply] = [left, this.readFrom(level + 1), work];
      left = (moment) => apply(before(moment), after(moment));
    }
    return left;
  }

  private readOne(): Expression {
    const token = this.tokens[this.at];
    this.at += 1;
    if (token === "(") {
      const inside = this.readFrom(0);
      this.expect(")");
      return inside;
    }
    if (token === "-" || token === "!") {
      const value = this.readOne();
      return token === "-" ? (moment) => -value(moment) : (moment) => (value(moment) === 0 ? 1 : 0);
    }
    if (/^\d/.test(token ?? "")) {
      const number = Number(token);
      return () => number;
    }
    if (functions[token] && this.tokens[this.at] === "(") {
      return this.readCall(functions[token]);
    }
    return names[token] ?? this.refuse();
  }

  private readCall(work: (...values: number[]) => number): Expression {
    const values: Expression[] = [];
    do {
      this.at += 1;
      values.push(this.readFrom(0));
    } while (this.tokens[this.at] === ",");
    this.expect(")");
    return (moment) => work(...values.map((value) => value(moment)));
  }

  private expect(token: string): void {
    if (this.tokens[this.at] !== token) {
      this.refuse();
    }
    this.at += 1;
  }

  private refuse(): never {
    throw new Error(`Not an expression of Lux: ${this.text}`);
  }
}

export function readExpression(text: string): Expression {
  return new Reader(text).read();
}

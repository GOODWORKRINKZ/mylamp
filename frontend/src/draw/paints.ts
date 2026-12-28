// Paints that a light can show: a LED is bright, so they are clean, and a dark one is a dim one.

export type Pot = { color: string; name: string };

export const pots: readonly Pot[] = [
  { color: "#ff2020", name: "Красный" },
  { color: "#ff7a00", name: "Оранжевый" },
  { color: "#ffd400", name: "Жёлтый" },
  { color: "#8cff00", name: "Салатовый" },
  { color: "#00b020", name: "Зелёный" },
  { color: "#00e0b8", name: "Бирюзовый" },
  { color: "#38b6ff", name: "Голубой" },
  { color: "#1440ff", name: "Синий" },
  { color: "#8a2bff", name: "Фиолетовый" },
  { color: "#ff4fb0", name: "Розовый" },
  { color: "#ffffff", name: "Белый" },
  { color: "#ffb47a", name: "Персиковый" },
  { color: "#8a4412", name: "Коричневый" },
  { color: "#7a7a7a", name: "Серый" },
  { color: "#0a1f66", name: "Тёмно-синий" },
  { color: "#000000", name: "Чёрный" },
];

// What stamps are painted with besides the pots.
export const shades: readonly string[] = [
  "#5a0808",
  "#7a3c00",
  "#7a6600",
  "#c89600",
  "#2f6b00",
  "#004d10",
  "#006b5c",
  "#004a80",
  "#3a0a80",
  "#80245a",
  "#c8c8c8",
  "#404040",
  "#ffd9b0",
  "#ffe98a",
  "#a8e0ff",
  "#ff9ccf",
];

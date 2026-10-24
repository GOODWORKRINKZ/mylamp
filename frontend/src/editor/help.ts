export type HelpItem = {
  term: string;
  description: string;
};

export type HelpSection = {
  title: string;
  items: HelpItem[];
};

export const editorHelpSections: HelpSection[] = [
  {
    title: "Полотно и переменные",
    items: [
      { term: "x / y", description: "Координаты пикселя: x — вокруг цилиндра (0..31, замкнуто), y — высота (0..15, 0 сверху)." },
      { term: "nx / ny", description: "Нормализованные координаты: nx = x / 32, ny = y / 15." },
      { term: "w / h / pi", description: "Константы: ширина 32, высота 16 и число пи." },
      { term: "t", description: "Секунды с момента запуска эффекта — у каждого эффекта свой интро." },
      { term: "dt", description: "Дельта времени между кадрами." },
      { term: "temp() / humidity()", description: "Показания датчика температуры и влажности." },
    ],
  },
  {
    title: "Функции",
    items: [
      { term: "sin / cos", description: "Колебания. Для бесшовности по кругу используй nx * 2 * pi * k." },
      { term: "abs / min / max / clamp", description: "Ограничения значений и модуль." },
      { term: "mix(a, b, k)", description: "Линейная интерполяция (синоним lerp)." },
      { term: "smoothstep(e0, e1, v) / ease(v)", description: "Мягкий порог и мягкий разгон 0..1 — основа плавных входов." },
      { term: "floor / fract / sqrt / pow / fmod", description: "Базовая математика. fract даёт пилу 0..1, tri — треугольник 0..1." },
      { term: "step(edge, v)", description: "1, если v >= edge, иначе 0. Удобно для мигания и масок." },
      { term: "noise(x, y, z)", description: "Плавный шум 0..1. Для бесшовности бери noise(cos(nx*2*pi), sin(nx*2*pi), t)." },
      { term: "dist(x1, y1, x2, y2)", description: "Расстояние с учётом замкнутости по x — кольца сходятся без шва." },
      { term: "random(max) / randf(max)", description: "Случайное число на пиксель / на кадр." },
      { term: "if(cond, a, b), &&, ||, !", description: "Условия и логика; сравнения дают 0 или 1." },
    ],
  },
  {
    title: "Слои и блоки",
    items: [
      { term: "effect \"name\"", description: "Имя эффекта." },
      { term: "sprite / text / palette", description: "Форма из bitmap, строка пиксельным шрифтом, именованные цвета." },
      { term: "layer { use, x, y, scale, rotation, frame }", description: "Слой размещает sprite; все поля — выражения." },
      { term: "color rgb(...) / hsv(...)", description: "Цвет слоя, может зависеть от x, y, nx, ny — считается на каждый пиксель." },
      { term: "alpha", description: "Прозрачность 0..1, тоже на пиксель: alpha = ease(t) даёт плавный вход." },
      { term: "smooth = 1", description: "Субпиксельное движение: дробные x/y и поворот без рывков." },
      { term: "blend / z / visible", description: "Режим наложения (normal, add, multiply, screen), порядок и видимость." },
      { term: "canvas { fade = 0.8 }", description: "Не очищать кадр, а гасить — хвосты и свечение." },
      { term: "clock { enabled, z, alpha, blend }", description: "Часы поверх эффекта: спрятать, утопить под слои или сделать полупрозрачными." },
      { term: "for k = 0; k < 10; k = k + 1 { layer ... }", description: "Размножает слои на этапе компиляции, k — константа внутри." },
      { term: "// комментарий", description: "Комментарии до конца строки допустимы." },
    ],
  },
  {
    title: "Горячие клавиши",
    items: [
      { term: "Ctrl+Enter", description: "Запустить на лампе." },
      { term: "Ctrl+S", description: "Сохранить preset." },
      { term: "Tab / Shift+Tab", description: "Отступ в два пробела." },
      { term: "Live", description: "Переключатель над редактором: лампа подхватывает код при каждом изменении." },
    ],
  },
];

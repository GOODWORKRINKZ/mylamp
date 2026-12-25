// Phrases that more than one window says.

// `code` comes from codeOf() in lampApi.ts, `texts` explain the codes of one kind of request.
export function explainError(code: string, texts: Record<string, string>): string {
  const [, status] = /^lamp-http-(\d+)$/.exec(code) ?? [];
  if (status) {
    return `Лампа ответила ошибкой ${status}. Обнови страницу и попробуй ещё раз.`;
  }
  if (code === "lamp-silent") {
    return "Лампа не отвечает. Проверь, что она включена и в той же сети.";
  }
  return texts[code] ?? `Неизвестная ошибка: ${code}.`;
}

export function describeDuration(seconds: number): string {
  const minutes = Math.floor(seconds / 60);
  const hours = Math.floor(minutes / 60);
  const days = Math.floor(hours / 24);
  if (days > 0) {
    return `${days} дн ${hours % 24} ч`;
  }
  if (hours > 0) {
    return `${hours} ч ${minutes % 60} мин`;
  }
  return minutes > 0 ? `${minutes} мин` : "меньше минуты";
}

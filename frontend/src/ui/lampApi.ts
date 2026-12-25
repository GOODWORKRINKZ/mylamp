// Talking to the lamp. It is a small machine: it may think for long, restart in the middle of an
// answer or move to another network and leave the page behind.

export class LampError extends Error {
  constructor(readonly code: string) {
    super(code);
  }
}

// "lamp-silent" when there was no answer, "lamp-http-…" for an answer without a reason,
// otherwise the code the lamp gave.
export function codeOf(error: unknown): string {
  return error instanceof LampError ? error.code : String(error);
}

export function codeInAnswer(status: number, body: string): string {
  try {
    const { error } = JSON.parse(body) as { error?: string };
    return error || `lamp-http-${status}`;
  } catch {
    return `lamp-http-${status}`;
  }
}

export async function askLamp(path: string, patienceMs: number, init: RequestInit): Promise<string> {
  const patience = new AbortController();
  const timer = window.setTimeout(() => patience.abort(), patienceMs);
  try {
    const response = await fetch(path, { ...init, cache: "no-store", signal: patience.signal });
    const body = await response.text();
    if (!response.ok) {
      throw new LampError(codeInAnswer(response.status, body));
    }
    return body;
  } catch (error) {
    throw error instanceof LampError ? error : new LampError("lamp-silent");
  } finally {
    window.clearTimeout(timer);
  }
}

export function pause(milliseconds: number): Promise<void> {
  return new Promise((resolve) => {
    window.setTimeout(resolve, milliseconds);
  });
}

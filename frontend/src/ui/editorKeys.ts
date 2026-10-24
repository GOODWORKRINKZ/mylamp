/**
 * Keyboard conveniences for the Lux textarea editor:
 *  - Tab inserts two spaces (Shift+Tab removes them),
 *  - Enter keeps the indentation of the current line and indents after `{`,
 *  - Ctrl/⌘+Enter runs the effect, Ctrl/⌘+S saves the preset.
 */

export type EditorKeyHandlers = {
  onRun: () => void;
  onSave: () => void;
};

const INDENT = "  ";

function dispatchInput(textarea: HTMLTextAreaElement): void {
  textarea.dispatchEvent(new Event("input", { bubbles: true }));
}

function replaceSelection(textarea: HTMLTextAreaElement, text: string, caretOffset = text.length): void {
  const start = textarea.selectionStart;
  const end = textarea.selectionEnd;
  const value = textarea.value;
  textarea.value = value.slice(0, start) + text + value.slice(end);
  const caret = start + caretOffset;
  textarea.setSelectionRange(caret, caret);
  dispatchInput(textarea);
}

function currentLineRange(textarea: HTMLTextAreaElement): { lineStart: number; line: string } {
  const value = textarea.value;
  const caret = textarea.selectionStart;
  const lineStart = value.lastIndexOf("\n", caret - 1) + 1;
  const lineEnd = value.indexOf("\n", caret);
  const line = value.slice(lineStart, lineEnd === -1 ? value.length : lineEnd);
  return { lineStart, line };
}

function handleTab(textarea: HTMLTextAreaElement, outdent: boolean): void {
  const start = textarea.selectionStart;
  const end = textarea.selectionEnd;
  const value = textarea.value;

  if (start === end && !outdent) {
    replaceSelection(textarea, INDENT);
    return;
  }

  // Multi-line (or outdent): shift every selected line.
  const blockStart = value.lastIndexOf("\n", start - 1) + 1;
  const blockEndIndex = value.indexOf("\n", end);
  const blockEnd = blockEndIndex === -1 ? value.length : blockEndIndex;
  const lines = value.slice(blockStart, blockEnd).split("\n");
  const shifted = lines.map((line) =>
    outdent ? line.replace(/^ {1,2}/, "") : INDENT + line,
  );
  const replacement = shifted.join("\n");
  textarea.value = value.slice(0, blockStart) + replacement + value.slice(blockEnd);
  const delta = replacement.length - (blockEnd - blockStart);
  textarea.setSelectionRange(blockStart, blockEnd + delta);
  dispatchInput(textarea);
}

function handleEnter(textarea: HTMLTextAreaElement): void {
  const { line } = currentLineRange(textarea);
  const caretInLine = textarea.selectionStart - (textarea.value.lastIndexOf("\n", textarea.selectionStart - 1) + 1);
  const before = line.slice(0, caretInLine);
  const after = line.slice(caretInLine);
  const indentMatch = before.match(/^[ \t]*/);
  let indent = indentMatch ? indentMatch[0] : "";
  const opensBlock = /\{\s*$/.test(before);
  if (opensBlock) {
    indent += INDENT;
  }

  // Typing Enter between `{` and `}` puts the brace on its own line.
  if (opensBlock && after.trimStart().startsWith("}")) {
    const baseIndent = indent.slice(0, Math.max(0, indent.length - INDENT.length));
    replaceSelection(textarea, "\n" + indent + "\n" + baseIndent, 1 + indent.length);
    return;
  }

  replaceSelection(textarea, "\n" + indent);
}

export function installEditorKeys(textarea: HTMLTextAreaElement, handlers: EditorKeyHandlers): void {
  textarea.addEventListener("keydown", (event) => {
    const modifier = event.ctrlKey || event.metaKey;

    if (modifier && event.key === "Enter") {
      event.preventDefault();
      handlers.onRun();
      return;
    }

    if (modifier && (event.key === "s" || event.key === "S" || event.key === "ы" || event.key === "Ы")) {
      event.preventDefault();
      handlers.onSave();
      return;
    }

    if (event.key === "Tab") {
      event.preventDefault();
      handleTab(textarea, event.shiftKey);
      return;
    }

    if (event.key === "Enter" && !event.shiftKey && !event.altKey) {
      event.preventDefault();
      handleEnter(textarea);
    }
  });
}

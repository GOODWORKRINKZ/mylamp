// Small helpers shared by the page and its dialogs. A missing element is not an error: not
// every variant of the markup has every field.

export function setText(id: string, value: string): void {
  const node = document.getElementById(id);
  if (node) {
    node.textContent = value;
  }
}

export function setElementDisabled(id: string, disabled: boolean): void {
  const node = document.getElementById(id) as HTMLButtonElement | HTMLSelectElement | HTMLInputElement | null;
  if (node) {
    node.disabled = disabled;
  }
}

export function getInputValue(id: string): string {
  const node = document.getElementById(id) as HTMLInputElement | HTMLSelectElement | null;
  return node?.value ?? "";
}

export function setInputValue(id: string, value: string): void {
  const node = document.getElementById(id) as HTMLInputElement | HTMLSelectElement | null;
  if (node) {
    node.value = value;
  }
}

export function toggleElementHidden(id: string, hidden: boolean): void {
  const node = document.getElementById(id);
  if (node) {
    node.hidden = hidden;
  }
}

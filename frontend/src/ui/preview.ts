/**
 * Live preview of the lamp framebuffer.
 *
 * Two views share the same frame data:
 *  - "flat": the 32×16 canvas unwrapped, one glowing dot per LED;
 *  - "cylinder": a pseudo-3D cylinder that slowly rotates (drag to spin),
 *    which shows how the seam at x=0/31 really looks on the lamp.
 *
 * Frame layout matches GET /api/frame: 16 rows × 32 columns × RGB, row-major,
 * rows = DSL y (height, 0 on top), columns = DSL x (around the cylinder).
 */

export type PreviewMode = "flat" | "cylinder";

export const PREVIEW_COLS = 32;
export const PREVIEW_ROWS = 16;
export const PREVIEW_FRAME_BYTES = PREVIEW_COLS * PREVIEW_ROWS * 3;

const AUTO_ROTATION_RAD_PER_SEC = 0.35;

export class LampPreview {
  private readonly ctx: CanvasRenderingContext2D;
  private readonly frame = new Uint8Array(PREVIEW_FRAME_BYTES);
  private hasFrame = false;
  private mode: PreviewMode = "flat";
  private rotation = 0;
  private lastTimestamp = 0;
  private animationHandle = 0;
  private dragging = false;
  private dragLastX = 0;
  private dragMoved = false;

  // `keepsMode`: a click does not change the view, the place is made for one of them.
  constructor(private readonly canvas: HTMLCanvasElement, keepsMode = false) {
    const context = canvas.getContext("2d");
    if (!context) {
      throw new Error("Canvas 2D context unavailable");
    }
    this.ctx = context;

    canvas.addEventListener("pointerdown", (event) => {
      if (this.mode !== "cylinder") return;
      this.dragging = true;
      this.dragMoved = false;
      this.dragLastX = event.clientX;
      canvas.setPointerCapture(event.pointerId);
    });
    canvas.addEventListener("pointermove", (event) => {
      if (!this.dragging) return;
      const dx = event.clientX - this.dragLastX;
      this.dragLastX = event.clientX;
      if (Math.abs(dx) > 0) this.dragMoved = true;
      // Full drag across the canvas ≈ one turn.
      this.rotation += (dx / Math.max(1, canvas.clientWidth)) * Math.PI * 2;
      this.draw();
    });
    const release = () => {
      this.dragging = false;
    };
    canvas.addEventListener("pointerup", release);
    canvas.addEventListener("pointercancel", release);
    canvas.addEventListener("click", () => {
      if (this.dragMoved || keepsMode) return;
      this.setMode(this.mode === "flat" ? "cylinder" : "flat");
      this.onModeChange?.(this.mode);
    });

    if (typeof ResizeObserver !== "undefined") {
      new ResizeObserver(() => this.draw()).observe(canvas);
    }
  }

  onModeChange: ((mode: PreviewMode) => void) | null = null;

  getMode(): PreviewMode {
    return this.mode;
  }

  setMode(mode: PreviewMode): void {
    this.mode = mode;
    this.draw();
  }

  // Turns the cylinder with this column to the viewer.
  face(column: number): void {
    this.rotation = -((column + 0.5) / PREVIEW_COLS) * Math.PI * 2;
  }

  setFrame(bytes: Uint8Array): void {
    if (bytes.length < PREVIEW_FRAME_BYTES) return;
    this.frame.set(bytes.subarray(0, PREVIEW_FRAME_BYTES));
    this.hasFrame = true;
    if (this.mode === "flat") {
      this.draw();
    }
  }

  start(): void {
    if (this.animationHandle) return;
    const tick = (timestamp: number) => {
      const dt = this.lastTimestamp ? Math.min(0.1, (timestamp - this.lastTimestamp) / 1000) : 0;
      this.lastTimestamp = timestamp;
      if (this.mode === "cylinder") {
        if (!this.dragging) {
          this.rotation += dt * AUTO_ROTATION_RAD_PER_SEC;
        }
        this.draw();
      }
      this.animationHandle = window.requestAnimationFrame(tick);
    };
    this.animationHandle = window.requestAnimationFrame(tick);
    this.draw();
  }

  stop(): void {
    if (this.animationHandle) {
      window.cancelAnimationFrame(this.animationHandle);
      this.animationHandle = 0;
    }
  }

  private fitCanvas(): { width: number; height: number } {
    const ratio = window.devicePixelRatio || 1;
    const cssWidth = Math.max(1, this.canvas.clientWidth || this.canvas.width);
    const cssHeight = Math.max(1, this.canvas.clientHeight || this.canvas.height);
    const width = Math.round(cssWidth * ratio);
    const height = Math.round(cssHeight * ratio);
    if (this.canvas.width !== width || this.canvas.height !== height) {
      this.canvas.width = width;
      this.canvas.height = height;
    }
    return { width, height };
  }

  private pixel(col: number, row: number): [number, number, number] {
    const index = (row * PREVIEW_COLS + col) * 3;
    return [this.frame[index], this.frame[index + 1], this.frame[index + 2]];
  }

  private draw(): void {
    const { width, height } = this.fitCanvas();
    const ctx = this.ctx;
    ctx.clearRect(0, 0, width, height);
    ctx.fillStyle = "#0d0a08";
    ctx.fillRect(0, 0, width, height);

    if (this.mode === "flat") {
      this.drawFlat(width, height);
    } else {
      this.drawCylinder(width, height);
    }

    if (!this.hasFrame) {
      ctx.fillStyle = "rgba(255, 220, 181, 0.55)";
      ctx.font = `${Math.round(height * 0.09)}px "IBM Plex Sans", "Segoe UI", sans-serif`;
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillText("ждём кадр с лампы…", width / 2, height / 2);
    }
  }

  private drawFlat(width: number, height: number): void {
    const ctx = this.ctx;
    const cellW = width / PREVIEW_COLS;
    const cellH = height / PREVIEW_ROWS;
    const radius = Math.min(cellW, cellH) * 0.36;

    for (let row = 0; row < PREVIEW_ROWS; row++) {
      for (let col = 0; col < PREVIEW_COLS; col++) {
        const [r, g, b] = this.pixel(col, row);
        const cx = col * cellW + cellW / 2;
        const cy = row * cellH + cellH / 2;
        const luma = r * 0.299 + g * 0.587 + b * 0.114;

        ctx.beginPath();
        ctx.arc(cx, cy, radius, 0, Math.PI * 2);
        if (luma < 2) {
          ctx.fillStyle = "rgba(255, 235, 215, 0.05)";
          ctx.fill();
          continue;
        }

        // Soft glow proportional to brightness, then the LED body.
        if (luma > 24) {
          ctx.save();
          ctx.shadowColor = `rgb(${r}, ${g}, ${b})`;
          ctx.shadowBlur = radius * (1 + luma / 128);
          ctx.fillStyle = `rgb(${r}, ${g}, ${b})`;
          ctx.fill();
          ctx.restore();
        }
        ctx.fillStyle = `rgb(${r}, ${g}, ${b})`;
        ctx.fill();
      }
    }
  }

  private drawCylinder(width: number, height: number): void {
    const ctx = this.ctx;
    const cx = width / 2;
    const radiusX = width * 0.44;
    const top = height * 0.08;
    const rowH = (height * 0.84) / PREVIEW_ROWS;
    const cellW = (Math.PI * 2 * radiusX) / PREVIEW_COLS;

    // Body outline for depth cues.
    ctx.strokeStyle = "rgba(255, 220, 181, 0.12)";
    ctx.lineWidth = Math.max(1, width / 320);
    ctx.beginPath();
    ctx.ellipse(cx, top - rowH * 0.2, radiusX + cellW * 0.4, rowH * 0.9, 0, 0, Math.PI * 2);
    ctx.stroke();
    ctx.beginPath();
    ctx.ellipse(cx, top + rowH * PREVIEW_ROWS + rowH * 0.2, radiusX + cellW * 0.4, rowH * 0.9, 0, Math.PI, Math.PI * 2, true);
    ctx.stroke();

    // Sort visible columns back-to-front so the nearest ones are painted last.
    const columns: Array<{ col: number; x: number; z: number }> = [];
    for (let col = 0; col < PREVIEW_COLS; col++) {
      const angle = (col / PREVIEW_COLS) * Math.PI * 2 + this.rotation;
      const z = Math.cos(angle);
      if (z <= 0.02) continue;
      columns.push({ col, x: cx + Math.sin(angle) * radiusX, z });
    }
    columns.sort((a, b) => a.z - b.z);

    for (const column of columns) {
      const w = Math.max(width / 160, cellW * column.z * 1.05);
      const shade = 0.3 + 0.7 * column.z;
      for (let row = 0; row < PREVIEW_ROWS; row++) {
        const [r, g, b] = this.pixel(column.col, row);
        const y = top + row * rowH + rowH * 0.1;
        const h = rowH * 0.8;
        const luma = r * 0.299 + g * 0.587 + b * 0.114;
        if (luma < 2) {
          ctx.fillStyle = `rgba(255, 235, 215, ${0.03 + 0.05 * column.z})`;
        } else {
          ctx.fillStyle = `rgb(${Math.round(r * shade)}, ${Math.round(g * shade)}, ${Math.round(b * shade)})`;
        }
        ctx.beginPath();
        const rx = Math.min(w / 2, h / 2);
        ctx.moveTo(column.x - w / 2 + rx, y);
        ctx.arcTo(column.x + w / 2, y, column.x + w / 2, y + h, rx);
        ctx.arcTo(column.x + w / 2, y + h, column.x - w / 2, y + h, rx);
        ctx.arcTo(column.x - w / 2, y + h, column.x - w / 2, y, rx);
        ctx.arcTo(column.x - w / 2, y, column.x + w / 2, y, rx);
        ctx.closePath();
        ctx.fill();
      }
    }

    // Seam marker: where x wraps from 31 back to 0.
    const seamAngle = this.rotation - (0.5 / PREVIEW_COLS) * Math.PI * 2;
    if (Math.cos(seamAngle) > 0.02) {
      const seamX = cx + Math.sin(seamAngle) * radiusX;
      ctx.strokeStyle = "rgba(255, 154, 99, 0.35)";
      ctx.setLineDash([3, 4]);
      ctx.beginPath();
      ctx.moveTo(seamX, top - rowH * 0.3);
      ctx.lineTo(seamX, top + rowH * PREVIEW_ROWS + rowH * 0.3);
      ctx.stroke();
      ctx.setLineDash([]);
    }
  }
}

// The whole lamp on the whole phone. The lamp is twice as wide as it is high, so the field lies
// along the phone: on a phone held upright the page is turned on its side, because a phone may be
// told never to turn it by itself.

const phoneSide = 500;

export type Room = { width: number; height: number; isTurned: boolean };

export function roomOn(width: number, height: number): Room {
  const isTurned = height > width;
  return isTurned ? { width: height, height: width, isTurned } : { width, height, isTurned };
}

// Where a finger is on a thing that lies on the page; `box` is its place on the glass. The top of a
// turned page is at the right edge of the glass.
export function placeOn(box: Pick<DOMRect, "left" | "top" | "right">, x: number, y: number, isTurned: boolean): [number, number] {
  return isTurned ? [y - box.top, box.right - x] : [x - box.left, y - box.top];
}

const pageOnItsSide = "(orientation: landscape)";

function isPhone(): boolean {
  return Math.min(window.screen.width, window.screen.height) <= phoneSide;
}

// The keyboard, too, leaves an upright phone a page wider than it is high: ask the phone itself.
function isOnItsSide(): boolean {
  const glass: ScreenOrientation | undefined = window.screen.orientation;
  return glass ? glass.type.startsWith("landscape") : window.matchMedia(pageOnItsSide).matches;
}

export class FullScreen {
  // The place the page has got, or null while the page is one of many things in the window.
  room: Room | null = null;

  constructor(private readonly page: HTMLElement, private readonly onChange: () => void) {
    window.addEventListener("resize", () => this.fit(this.room !== null));
    document.addEventListener("fullscreenchange", () => {
      if (!document.fullscreenElement) {
        this.leave(); // The phone has its own way back.
      }
    });
    window.matchMedia(pageOnItsSide).addEventListener("change", () => this.follow());
    const glass: ScreenOrientation | undefined = window.screen.orientation;
    glass?.addEventListener("change", () => this.follow());
  }

  // Whoever turns the phone wants the field along it; whoever turns it back is done.
  follow(): void {
    if (this.page.hidden || !isPhone()) {
      return;
    }
    if (isOnItsSide()) {
      this.fit(true);
    } else {
      this.leave();
    }
  }

  // Only a finger may ask the browser to hide its bars and to turn the page, and not every browser
  // listens.
  async enter(): Promise<void> {
    this.fit(true);
    try {
      await document.documentElement.requestFullscreen({ navigationUI: "hide" });
      await window.screen.orientation.lock("landscape");
    } catch {
      // The page is turned all the same.
    }
  }

  leave(): void {
    if (this.room) {
      this.fit(false);
      if (document.fullscreenElement) {
        void document.exitFullscreen();
      }
    }
  }

  private fit(isWanted: boolean): void {
    const { page } = this;
    this.room = isWanted ? roomOn(window.innerWidth, window.innerHeight) : null;
    page.classList.toggle("draw--full", isWanted);
    page.classList.toggle("draw--turned", this.room?.isTurned ?? false);
    page.style.setProperty("--room-width", `${this.room?.width ?? 0}px`);
    page.style.setProperty("--room-height", `${this.room?.height ?? 0}px`);
    this.onChange();
  }
}

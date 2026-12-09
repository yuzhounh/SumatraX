import { basename, resolve } from "node:path";
import { pollUntil, runStandalone, SLOW_BUILD_FACTOR, writeAppdata } from "./util.ts";
import { findCanvas, FRAME_CLASS, killAndWait, launchSumatra, waitForFrame } from "./win-automation.ts";
import {
  enumWindows,
  findChildWindow,
  getClassName,
  getClientRect,
  getWindowPid,
  getWindowText,
  isWindowVisible,
  MK_LBUTTON,
  packCoords,
  sendMessage,
  setProcessDpiAware,
  WM_LBUTTONDOWN,
  WM_LBUTTONUP,
  WM_MOUSEMOVE,
} from "./winapi.ts";

const DETACHED_PDF = resolve("tests/xmp-properties.pdf");
const REMAINING_PDF = resolve("tests/issue-6101.pdf");
const TIMEOUT_MS = 8000 * SLOW_BUILD_FACTOR;

export async function testit(): Promise<void> {
  setProcessDpiAware();
  const appdata = writeAppdata("detached-tab-window", "NoHomeTab = true\nUseTabs = true");
  const proc = launchSumatra(["-appdata", appdata, DETACHED_PDF, REMAINING_PDF]);
  try {
    const source = await waitForFrame(proc.pid!, TIMEOUT_MS);
    await pollUntil(
      () => getWindowText(source),
      (title) => title.includes(basename(REMAINING_PDF)),
      { timeoutMs: TIMEOUT_MS, error: "The source window did not open both PDFs" },
    );
    const strip = findChildWindow(source, "SumatraTabsCtrlClass");
    const bounds = getClientRect(strip);
    const tab = packCoords(55, Math.floor(bounds.bottom / 2));
    const outside = packCoords(55, bounds.bottom + 120);
    sendMessage(strip, WM_LBUTTONDOWN, MK_LBUTTON, tab);
    sendMessage(strip, WM_MOUSEMOVE, MK_LBUTTON, outside);
    sendMessage(strip, WM_LBUTTONUP, 0, outside);

    const detached = await pollUntil(
      () => {
        let found = 0;
        enumWindows((hwnd) => {
          if (hwnd === source || getWindowPid(hwnd) !== proc.pid || getClassName(hwnd) !== FRAME_CLASS) {
            return true;
          }
          if (!getWindowText(hwnd).includes(basename(DETACHED_PDF))) {
            return true;
          }
          found = hwnd;
          return false;
        });
        return found;
      },
      (hwnd) => hwnd !== 0,
      { timeoutMs: TIMEOUT_MS, error: "Dragging the first PDF did not create its own window" },
    );
    if (!isWindowVisible(detached) || !isWindowVisible(findCanvas(detached))) {
      throw new Error("The detached PDF loaded, but its window or canvas is hidden");
    }
    if (!isWindowVisible(source) || !getWindowText(source).includes(basename(REMAINING_PDF))) {
      throw new Error("The original window did not keep the remaining PDF visible");
    }
  } finally {
    await killAndWait(proc);
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}

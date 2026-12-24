import { createRoot } from "react-dom/client";
import {
  CaptureUpdateAction,
  Excalidraw,
  sceneCoordsToViewportCoords,
  viewportCoordsToSceneCoords,
} from "@excalidraw/excalidraw";
import type { ExcalidrawImperativeAPI as API } from "@excalidraw/excalidraw/types";
import type { ExcalidrawElement as Element } from "@excalidraw/excalidraw/element/types";
import { trace, bounds, select, type Trace, type Point } from "./geometry.ts";

type Signal<T extends unknown[]> = { connect(callback: (...args: T) => void): void };
interface Bridge {
  opened: Signal<[string, string]>;
  result: Signal<[number, string]>;
  picked: Signal<[string]>;
  updates: Signal<[string]>;
  requestFlush: Signal<[number]>;
  ready(): void;
  mounted(s: string): void;
  scene(s: string, data: string, done: (ok: boolean) => void): void;
  flushed(s: string, serial: number, ok: boolean): void;
  recognize(s: string, revision: number, data: string): void;
  cancel(s: string): void;
  pick(s: string): void;
  preview(s: string, address: string, create: boolean, reply: (p: Preview) => void): void;
  linkCell(s: string, request: string, reply: (error: string) => void): void;
  unlink(s: string, id: string, reply: (error: string) => void): void;
}
declare const qt: { webChannelTransport: unknown };
declare const QWebChannel: new (
  transport: unknown,
  ready: (c: { objects: { sketch: Bridge } }) => void,
) => unknown;
const el = (id: string) => document.getElementById(id)!;
const status = el("status"),
  canvas = el("canvas"),
  loop = el("loop"),
  review = el("review");
const root = createRoot(canvas);
let api: API,
  bridge: Bridge,
  session = "",
  editorSession = "",
  signature = "",
  saved = "",
  order: string[] = [];
let pointer: number | null = null,
  gesture = 0,
  penOnly = false,
  lasso = false;
const elements = () => api.getSceneElements().filter((e) => !e.isDeleted);
const strokes = () => elements().filter((e) => e.type === "freedraw");
function commit(done?: (ok: boolean) => void) {
  if (!api || editorSession !== session || pointer !== null) {
    done?.(false);
    return;
  }
  const all = elements();
  const version = all.map((e) => e.id + ":" + e.versionNonce).join(",");
  if (version === signature && (!done || saved === version)) {
    done?.(true);
    return;
  }
  if (version !== signature && !review.hidden) closeReview();
  signature = version;
  const ids = strokes().map((e) => e.id);
  const known = new Set(order);
  order.push(...ids.filter((id) => !known.has(id)));
  const active = new Set(ids);
  const payload = JSON.stringify({ elements: all, order: order.filter((id) => active.has(id)) });
  const key = session;
  bridge.scene(key, payload, (ok) => {
    if (key !== session) return;
    if (ok) saved = version;
    else status.textContent = "Unsupported element or oversized drawing. Undo this change.";
    done?.(ok);
  });
}
function changed() {
  if (!api) return;
  redraw();
  if (pointer === null) commit();
}
function open(key: string, raw: string) {
  const initial = JSON.parse(raw);
  if (session) closeReview();
  session = key;
  links.clear();
  order = initial.order;
  pointer = null;
  signature = saved = initial.elements.map((e: Element) => e.id + ":" + e.versionNonce).join(",");
  status.textContent = "Draw a label, then circle it";
  root.render(
    <Excalidraw
      key={key}
      initialData={{ elements: initial.elements }}
      excalidrawAPI={(instance) => {
        if (key !== session) return;
        api = instance;
        editorSession = key;
        requestAnimationFrame(() => {
          if (key !== session || !canvas.querySelector("canvas")) return;
          // Link deltas can arrive while React replaces the previous tab's canvas.
          renderValues();
          bridge.mounted(key);
        });
      }}
      onChange={() => {
        if (key === session && editorSession === session) changed();
      }}
      onPaste={() => false}
      onLinkOpen={(_, event) => event.preventDefault()}
      validateEmbeddable={false}
      aiEnabled={false}
      UIOptions={{
        tools: { image: false },
        canvasActions: {
          loadScene: false,
          saveToActiveFile: false,
          export: false,
          saveAsImage: false,
          toggleTheme: false,
        },
      }}
    />,
  );
}
new QWebChannel(qt.webChannelTransport, (c) => {
  bridge = c.objects.sketch;
  bridge.opened.connect(open);
  bridge.requestFlush.connect((serial) =>
    requestAnimationFrame(() => commit((ok) => bridge.flushed(session, serial, ok))),
  );
  bridge.result.connect(receive);
  bridge.updates.connect(updateValues);
  bridge.picked.connect((address) => {
    if (picking && !review.hidden) {
      picking = false;
      input("target").value = address;
      preview();
    }
  });
  bridge.ready();
});
let drag: { id: number; x: number; y: number } | undefined;
el("only").onchange = (e) => {
  penOnly = (e.target as HTMLInputElement).checked;
  el("pan").hidden = !penOnly;
  el("pan").ariaPressed = "false";
  drag = undefined;
};
el("pan").onclick = () => {
  el("pan").ariaPressed = el("pan").ariaPressed === "true" ? "false" : "true";
  drag = undefined;
};
el("draw").onclick = () => {
  closeReview();
  api?.setActiveTool({ type: "freedraw", locked: true });
};
for (const type of ["drop", "dragover", "paste"])
  window.addEventListener(
    type,
    (e) => {
      if (canvas.contains(e.target as Node)) {
        e.preventDefault();
        e.stopImmediatePropagation();
      }
    },
    true,
  );

// Reject touch and synthetic mouse input before the editor sees a palm-first gesture.
function blocked(event: PointerEvent) {
  return (
    penOnly &&
    event.pointerType !== "pen" &&
    (loop.contains(event.target as Node) || canvas.contains(event.target as Node))
  );
}
for (const type of ["pointerdown", "pointermove", "pointerup", "pointercancel"] as const) {
  window.addEventListener(
    type,
    (event) => {
      if (blocked(event)) {
        if (
          api &&
          event.pointerType === "touch" &&
          el("pan").ariaPressed === "true" &&
          !lasso &&
          pointer === null
        ) {
          if (type === "pointerdown" && !drag)
            drag = { id: event.pointerId, x: event.clientX, y: event.clientY };
          else if (drag?.id === event.pointerId && type === "pointermove") {
            const { scrollX, scrollY, zoom } = api.getAppState();
            api.updateScene({
              appState: {
                scrollX: scrollX + (event.clientX - drag.x) / zoom.value,
                scrollY: scrollY + (event.clientY - drag.y) / zoom.value,
              },
              captureUpdate: CaptureUpdateAction.NEVER,
            });
            drag.x = event.clientX;
            drag.y = event.clientY;
          }
        }
        if ((type === "pointerup" || type === "pointercancel") && drag?.id === event.pointerId)
          drag = undefined;
        event.preventDefault();
        event.stopImmediatePropagation();
        return;
      }
      if (type === "pointerdown" && canvas.contains(event.target as Node)) {
        drag = undefined;
        ++gesture;
        pointer = event.pointerId;
        document.body.dataset.pointer = event.pointerType;
      }
      if ((type === "pointerup" || type === "pointercancel") && pointer === event.pointerId) {
        const id = gesture;
        requestAnimationFrame(() => {
          if (gesture === id) {
            pointer = null;
            commit();
          }
        });
      }
    },
    true,
  );
}
for (const type of ["touchstart", "touchmove", "touchend"] as const)
  window.addEventListener(
    type,
    (e) => {
      if (penOnly && (canvas.contains(e.target as Node) || e.target === loop)) {
        e.preventDefault();
        e.stopImmediatePropagation();
      }
    },
    { capture: true, passive: false },
  );

// The loop is entirely outside Excalidraw and never enters its undo stack.
let polygon: Point[] = [],
  selection: Trace[] = [],
  revision = 0,
  drawing: number | null = null;
let edited = false;
const toScene = (e: PointerEvent): Point => {
  const { x, y } = viewportCoordsToSceneCoords(e, api.getAppState());
  return [x, y];
};
const project = ([sceneX, sceneY]: Point) =>
  sceneCoordsToViewportCoords({ sceneX, sceneY }, api.getAppState());
function path(points: Point[], active = false) {
  const line = document.createElementNS("http://www.w3.org/2000/svg", "polyline");
  line.setAttribute(
    "points",
    points
      .map((p) => {
        const v = project(p);
        return v.x + "," + v.y;
      })
      .join(" "),
  );
  line.setAttribute("fill", active ? "#0877ab12" : "none");
  line.setAttribute("stroke", active ? "#00749a" : "#0984bda8");
  line.setAttribute("stroke-width", active ? "2" : "6");
  line.setAttribute("stroke-linecap", "round");
  line.setAttribute("stroke-linejoin", "round");
  if (active) line.setAttribute("stroke-dasharray", "6 3");
  loop.append(line);
}
function redraw() {
  renderValues();
  loop.replaceChildren();
  if (lasso) path(polygon, true);
  if (selection.length) {
    for (const s of selection) path(s.points.length === 1 ? [s.points[0], s.points[0]] : s.points);
    const { r, b } = bounds(selection.flatMap((t) => t.points));
    const pos = project([r, b]);
    review.style.left = Math.max(4, Math.min(innerWidth - review.offsetWidth - 6, pos.x + 16)) + "px";
    review.style.top = Math.max(46, Math.min(innerHeight - review.offsetHeight - 6, pos.y - 30)) + "px";
  }
}
function closeReview() {
  picking = false;
  ++revision;
  if (session) bridge.cancel(session);
  polygon = [];
  selection = [];
  drawing = null;
  review.hidden = true;
  loop.classList.remove("active");
  lasso = false;
  status.textContent = "Draw a label, then circle it";
  redraw();
}
el("lasso").onclick = () => {
  if (!api) return;
  const toggle = !lasso;
  closeReview();
  if (!toggle) return;
  lasso = true;
  loop.classList.add("active");
  status.textContent = "Circle one label · Esc cancels";
};
window.addEventListener(
  "keydown",
  (e) => {
    if (e.key === "Escape" && (lasso || !review.hidden)) {
      e.preventDefault();
      e.stopImmediatePropagation();
      closeReview();
    }
  },
  true,
);
loop.onpointerdown = (e) => {
  if (!lasso || drawing !== null || e.button !== 0 || blocked(e)) return;
  drawing = e.pointerId;
  loop.setPointerCapture(e.pointerId);
  polygon = [toScene(e)];
};
loop.onpointermove = (e) => {
  if (e.pointerId !== drawing) return;
  const samples = e.getCoalescedEvents?.() || [];
  for (const sample of samples.length ? samples : [e]) {
    if (polygon.length >= 1024) polygon = polygon.filter((_, i) => i % 2 === 0);
    polygon.push(toScene(sample));
  }
  redraw();
};
loop.onpointercancel = closeReview;
loop.onpointerup = (e) => {
  if (e.pointerId !== drawing) return;
  drawing = null;
  loop.classList.remove("active");
  lasso = false;
  try {
    selection = select(strokes(), order, polygon);
  } catch {
    closeReview();
    status.textContent = "Try a smaller lasso";
    return;
  }
  if (!selection.length) {
    closeReview();
    status.textContent = "No whole pen strokes inside. Try again.";
    return;
  }
  edited = false;
  review.innerHTML = `
    <h3>Review label</h3>
    <input id="phrase" aria-label="Label" placeholder="Type or correct the label" maxlength="160">
    <div id="words"></div>
    <small id="hint"></small>
    <div>
      <select id="mode" aria-label="Link mode">
        <option>Link existing cell</option><option>Create parameter</option>
      </select>
      <button id="pick">Pick in grid</button>
    </div>
    <div><input id="target" placeholder="B6 or alias" aria-label="Cell or alias">
      <button class="primary" id="bind">Bind</button></div>
    <output id="preview"></output>
    <div id="actions">
      <button id="unlink" hidden>Unlink</button>
      <button id="again">Retry</button>
      <button id="cancel">Cancel</button>
    </div>`;
  review.hidden = false;
  status.textContent = selection.length + " strokes · Lasso again to refine";
  el("cancel").onclick = closeReview;
  el("again").onclick = () => {
    edited = false;
    recognize();
  };
  el("phrase").oninput = () => {
    edited = true;
  };
  const found = [...links.entries()].find(
    ([, link]) =>
      link.strokes.length === selection.length && link.strokes.every((id, i) => selection[i].id === id),
  );
  currentId = found?.[0] || "";
  if (found) {
    input("phrase").value = found[1].label;
    input("target").value = found[1].address;
    el("hint").textContent = "Linked to " + found[1].source + ". Rebind or unlink to change it.";
    el("bind").textContent = "Rebind";
    el("unlink").hidden = false;
    el("unlink").onclick = () => bridge.unlink(session, currentId, finish(revision));
  }
  input("target").oninput = () => {
    picking = false;
    preview();
  };
  el("mode").onchange = () => {
    picking = false;
    input("target").value = "";
    input("target").placeholder = creating() ? "A7,B7" : "B6 or alias";
    el("pick").hidden = creating();
    preview();
  };
  el("pick").onclick = () => {
    picking = true;
    el("preview").textContent = "Click a cell in the grid";
    bridge.pick(session);
  };
  el("bind").onclick = () => {
    const data = {
      id: currentId,
      label: input("phrase").value,
      create: creating(),
      target: input("target").value,
      strokes: selection.map((t) => t.id),
    };
    bridge.linkCell(session, JSON.stringify(data), finish(revision));
  };
  if (!found) recognize();
  preview();
  redraw();
};
function recognize() {
  const rev = ++revision;
  el("hint").textContent = "Reading handwriting…";
  const payload = JSON.stringify(selection);
  if (payload.length > 1024 * 1024 || selection.length > 256) {
    el("hint").textContent = "Large selection. Type a label or select fewer strokes.";
    return;
  }
  requestAnimationFrame(() =>
    requestAnimationFrame(() => {
      if (rev === revision) bridge.recognize(session, rev, payload);
    }),
  );
}
const input = (id: string) => el(id) as HTMLInputElement;
function receive(rev: number, data: string) {
  if (rev !== revision || review.hidden) return;
  const answer = JSON.parse(data);
  if (!edited && answer.text) input("phrase").value = answer.text.slice(0, 160);
  el("hint").textContent = answer.note || "Correct the label if needed.";
  el("words").replaceChildren();
  const words: string[] = [];
  for (const { options } of answer.words) {
    const i = words.push(options[0]) - 1;
    if (options.length < 2) continue;
    const dropdown = document.createElement("select");
    dropdown.setAttribute("aria-label", "Word " + (i + 1));
    for (const choice of options) dropdown.add(new Option(choice, choice));
    dropdown.onchange = () => {
      words[i] = dropdown.value;
      input("phrase").value = words.join(" ").slice(0, 160);
      edited = true;
    };
    el("words").append(dropdown);
  }
  redraw();
}
window.addEventListener("resize", () => {
  if (api) redraw();
});
type Preview = {
  needsSheet?: boolean;
  address?: string;
  value?: string;
  labelCell?: string;
  pair?: string;
};
type Link = {
  source: string;
  label: string;
  address: string;
  value: string;
  strokes: string[];
  dx: number;
  dy: number;
};
const links = new Map<string, Link>();
let currentId = "",
  picking = false,
  query = 0;
const creating = () => (el("mode") as HTMLSelectElement).selectedIndex === 1;
function preview() {
  const n = ++query,
    target = input("target").value,
    create = creating();
  input("bind").disabled = true;
  bridge.preview(session, target, create, (p) => {
    if (n !== query || review.hidden || picking) return;
    if (p.needsSheet) {
      input("pick").disabled = true;
      input("target").disabled = true;
      input("mode").disabled = true;
      el("preview").textContent = "Use Combine to add a sheet to this tab and link a value.";
      return;
    }
    if (!p.address) {
      el("preview").textContent = create
        ? "Choose two unused cells, e.g. A7,B7"
        : "Enter a cell address or alias";
      return;
    }
    if (create && p.pair) input("target").value = p.pair;
    el("preview").textContent = create
      ? "Label in " + p.labelCell + " · enter value in " + p.address
      : p.address + "   " + (p.value || "(blank)");
    input("bind").disabled = false;
    redraw();
  });
}
function finish(rev: number) {
  return (error: string) => {
    if (revision !== rev || review.hidden) return;
    if (error) {
      el("preview").textContent = error;
      return;
    }
    closeReview();
  };
}
function updateValues(data: string) {
  for (const [id, link] of Object.entries(JSON.parse(data) as Record<string, Link | null>)) {
    if (link) links.set(id, link);
    else links.delete(id);
  }
  if (api && editorSession === session) renderValues();
}
function renderValues() {
  const values = el("values");
  if (!api || !links.size) {
    values.replaceChildren();
    return;
  }
  const scene = new Map(
    strokes()
      .filter((e) => e.opacity > 0)
      .map((e) => [e.id, e]),
  );
  const fragment = document.createDocumentFragment();
  for (const [id, link] of links) {
    if (!link.strokes.every((key) => scene.has(key))) continue;
    const box = bounds(link.strokes.flatMap((key) => trace(scene.get(key)!).points));
    const pos = project([box.r + link.dx, (box.b + box.t) / 2 + link.dy]);
    const node = document.createElement("span");
    node.dataset.link = id;
    node.textContent = link.value || "(blank)";
    node.style.left = pos.x + "px";
    node.style.top = pos.y + "px";
    node.style.fontSize = Math.max(13, Math.min(44, 18 * api.getAppState().zoom.value)) + "px";
    fragment.append(node);
  }
  values.replaceChildren(fragment);
}

export type Point = readonly [number, number];
export type Stroke = {
  id: string;
  x: number;
  y: number;
  angle: number;
  points: readonly Point[];
  type: string;
  isDeleted: boolean;
  opacity: number;
};
export type Trace = { id: string; points: Point[] };

export function bounds(points: readonly Point[]) {
  let l = Infinity,
    t = Infinity,
    r = -Infinity,
    b = -Infinity;
  for (const [x, y] of points) {
    l = Math.min(l, x);
    t = Math.min(t, y);
    r = Math.max(r, x);
    b = Math.max(b, y);
  }
  return { l, t, r, b };
}

// Freedraw points already incorporate resize. Rotation is around their local bounding box.
export function trace(e: Stroke): Trace {
  const { l, t, r, b } = bounds(e.points),
    cx = (l + r) / 2,
    cy = (t + b) / 2;
  const c = Math.cos(e.angle),
    s = Math.sin(e.angle);
  return {
    id: e.id,
    points: e.points.map(([x, y]) => [
      e.x + cx + (x - cx) * c - (y - cy) * s,
      e.y + cy + (x - cx) * s + (y - cy) * c,
    ]),
  };
}
function inside([x, y]: Point, loop: Point[]) {
  let hit = false;
  for (let i = 0, j = loop.length - 1; i < loop.length; j = i++) {
    const [a, b] = loop[i],
      [c, d] = loop[j];
    if (b > y !== d > y && x < ((c - a) * (y - b)) / (d - b) + a) hit = !hit;
  }
  return hit;
}
export function select(strokes: Stroke[], order: string[], loop: Point[]) {
  if (loop.length < 3) return [];
  const rank = new Map(order.map((id, i) => [id, i]));
  const box = bounds(loop);
  let budget = 8000000;
  return strokes
    .filter((e) => e.type === "freedraw" && !e.isDeleted && e.opacity > 0 && e.points.length)
    .map(trace)
    .filter((t) =>
      t.points.every((p) => {
        if (p[0] < box.l || p[0] > box.r || p[1] < box.t || p[1] > box.b) return false;
        if ((budget -= loop.length) < 0) throw Error("Try a smaller lasso");
        return inside(p, loop);
      }),
    )
    .sort((a, b) => rank.get(a.id)! - rank.get(b.id)!);
}

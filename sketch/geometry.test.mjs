import test from "node:test";
import assert from "node:assert/strict";
import { select, trace } from "./geometry.ts";
const loop = [
  [0, 0],
  [10, 0],
  [10, 10],
  [0, 10],
];
const dot = {
  type: "freedraw",
  id: "dot",
  x: 2,
  y: 4,
  angle: 0,
  points: [[0, 0]],
  opacity: 100,
  isDeleted: false,
};
test("dots, adjacent handwriting, hidden ink, geometry, outline and capture order", () => {
  const strokes = [
    dot,
    {
      ...dot,
      id: "word",
      points: [
        [1, 1],
        [3, 2],
      ],
    },
    { ...dot, x: 11 },
    { ...dot, isDeleted: true },
    { ...dot, type: "rectangle" },
    { ...dot, opacity: 0 },
    {
      ...dot,
      points: [
        [-6, 1],
        [2, 2],
        [13, 1],
      ],
    },
  ];
  assert.deepEqual(
    select(strokes, ["word", "dot"], loop).map((t) => t.id),
    ["word", "dot"],
  );
  assert.deepEqual(select(strokes, [], []), []);
});
test("rotation around updated geometry with a negative local offset", () => {
  const t = trace({
    ...dot,
    angle: Math.PI / 2,
    points: [
      [-2, 0],
      [4, 0],
    ],
  });
  assert.deepEqual(
    t.points.map((p) => p.map(Math.round)),
    [
      [3, 1],
      [3, 7],
    ],
  );
});

# ThickMarks

> ThickMarks is the glue between staring at cutting boards on Instagram, ChatGPT, and building the damn cutting board.

**Measure twice. Calculate once.**

Someone sees a cutting board they like, talks through a design with ChatGPT, and decides to spend Saturday making it. By the time they get to the garage, the lumber they bought is a different width than they planned, the laptop is in the living room, and they’ve lost count of how many strips they cut.

ThickMarks helps them figure out what to buy, what to cut, and what’s left to do. A good Saturday ends with a cutting board.

## Follow the project

### On the couch — Will this work?

I want an 18″ × 12″ board with alternating strips of maple and walnut. If each strip finishes at 1½″ wide, how many do I need?

Let me type `12" / 1 1/2"` and see **8**. I can write that on paper and close the app. That’s a successful session.

If I keep going, let me name the dimensions, save the reasoning beside them, and use those same numbers in a cut list. If I already have a CSV or a plan from a conversation, let me start there. Instagram and ChatGPT are examples of where ideas come from. Nobody needs an account with either service to use ThickMarks.

### At the lumber store — What do I need to buy?

Walnut is expensive. I want two walnut accent strips instead of four. Let me change that once and see the new shopping quantities. I should be able to check off the maple without scrolling through the math that got me there.

Keep finished dimensions, rough stock, and allowances for kerf and trimming distinct. Eight finished strips tell me what goes into the board. How much lumber I need depends on what I lose along the way. Make those assumptions easy to find and change.

### In the garage — Where was I?

Put the next measurement and the remaining work where I can see them at a glance.

**Maple strips · 1½″ wide · 4 of 6 cut · [−] [+]**

Let me record a cut with one tap and undo a mistaken tap just as easily. If I stop for lunch, the count should still be there when I get back.

If I change the width after four cuts, update the plan and remember what I actually cut. Tell me plainly what needs review.

> You cut 4 maple strips at 1½″. The plan now calls for 1⅝″.

A formula can change instantly. Wood already went through the saw.

### Six months later — Can I make another one?

Let me reopen the project, see why I chose those dimensions, and reuse the plan without losing the original. The notes I wrote to myself are as valuable as the numbers.

## Rules for product decisions

1. **Protect the five-second calculation.** Launch, type, get an answer. No project setup, template picker, sign-in, or mandatory tour. A pencil and paper are perfectly good companions to ThickMarks.
2. **Speak the way people measure.** Accept mixed fractions and familiar unit notation. Show the mark someone can find on a tape. Make rounding visible and keep the full value for later calculations.
3. **Enter a fact once.** A scratchpad can explain a dimension. A sheet can calculate with it. A cut list can show it. A checklist can track the work. Keep related views connected so nobody has to reconcile separate copies.
4. **Spend attention where mistakes cost material.** Skip confirmation dialogs for routine, reversible actions. Draw attention to incompatible units, stale measurements, and changes that affect completed work. Explain what happened and what the person can do next.
5. **Let the user decide how far to go.** A single calculation, an existing CSV, and a multi-document project are all valid ways to use ThickMarks. Keep everyday work available offline and files under the user’s control.
6. **Use shop language.** Prefer “2 strips left” over “66.7% completion.” Lead with the answer. Keep the math available for anyone who wants to check it.

## Scope for Codex

Read this file before changing a workflow. Use the implementation plan and architecture documentation for technical details. The story above describes the intended experience. It does not authorize every feature needed to deliver it on every device.

**Build now** — Preserve the scratchpad and quick calculator. Add local projects, CSV and TSV editing, basic dimensional spreadsheets with a documented subset of FreeCAD-compatible functions, and spreadsheet-backed cut lists and checklists. A shopping list is a use of a checklist. Document the destination and clearly label what ships today.

**Also in scope** — Optional local FreeCAD linking and inspection of explicitly authored solid models. Keep joint decisions with the person building the project.

**Leave for later** — Mobile and browser deployment, cross-device sync, Todoist, and all Pro infrastructure. Keep the calculator free. Local FreeCAD spreadsheet integration belongs in the free product. Device sync and optional service integrations are potential paid conveniences.

**Keep the scope grounded** — Borrow useful ideas from Excel, Mathcad, and CAD tools. Feature parity is never a reason to expand the roadmap. A capable expression engine can serve other purposes without turning the app into a finance suite or an engineering workstation. The cutting-board example is a design test, not a request for a cutting-board wizard.

## Before merging a user-facing change

Name the moment in a real project that gets easier. Then show it.

- What did the person have to type, remember, copy, or tap before? What do they do now?
- Which mistake becomes easier to catch before it costs a board or a second trip to the store?
- Can someone still open ThickMarks, divide 49⅜″ by three, write down the answer, and leave?
- If a dimension changes halfway through the build, can the person tell the revised plan from the work already done?

For a quick demo, change the walnut count on the couch, check off the maple at the store, then record four cuts and revise the width in the garage. If you have to explain the dependency graph to show why the feature helps, try the demo again from the woodworker’s side of the bench.

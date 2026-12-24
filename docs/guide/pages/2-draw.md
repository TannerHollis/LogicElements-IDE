# Finding an element {#catalog}

Type part of a name in the search box, then drag the element onto the sheet. A double-click places it too.

The four buttons under the search box hide groups that many projects don't need.

| Button | Shows or hides |
|---|---|
| **DSP** | Filters, RMS, PID |
| **PROT** | Protective relays and phasors |
| **ANLG** | Analog inputs and outputs |
| **CMPLX** | Arithmetic with complex numbers |

Press [[F1]] with an element selected, or right-click it and choose **Help on**, to open its page in the reference.

**Port Input** and **Port Output** are for the inside of a module. Elsewhere they have no meaning. {p:edit-module}

All elements are listed on page {p:elements}.

===

![A search for “timer”.](catalog.png){crop=34 w=50}

![The reference page of the on-delay timer.](element-reference.png)

# Moving around the sheet {#move}

| To | Do this |
|---|---|
| Move the sheet | Drag with the middle button |
| Zoom | Turn the wheel, or [[+]] and [[-]] |
| Zoom to 100% | [[Ctrl+0]] |
| See everything | [[Ctrl+F]] |
| Select one | Click it |
| Select several | Drag around them, or [[Ctrl]]-click each |
| Copy, cut, paste | [[Ctrl+C]] [[Ctrl+X]] [[Ctrl+V]] |
| Delete | [[Delete]] |

Paste puts the elements at the pointer.

## The grid

Elements snap to a grid of 20 pixels. Turn snapping off with the magnet in the toolbar. The distance, 5 to 50 pixels, is in **File > Options > Canvas & Grid**.

===

## Straightening up

Select two or more elements and use the toolbar or a right-click. With three or more, **Distribute** evens out the gaps.

@pair ![Before](align-before.png) ![Aligned left, then distributed](align-after.png)

# Wires {#wires}

Click a pin, then click another one. Dragging from pin to pin does the same. The wire snaps to a pin when you come within 18 pixels of it. [[Esc]] drops a wire that you have started.

A wire joins an output, drawn as a square, and an input, drawn as a circle.

- An output can feed any number of inputs.
- An input takes one wire. A new one replaces the old one.
- Both pins must have the same type.

When two pins refuse to connect, look at their colors first. The IDE never converts between types on its own.

To delete a wire, select it and press [[Delete]], or right-click it.

===

![One register of each type, wired to something that accepts it.](wire-types.png){h=3.5}

| Type | Holds | Wire |
|---|---|---|
| Boolean | On or off | @swatch(bool) red |
| Integer | Whole numbers | @swatch(int) blue |
| Float | Measurements and results | @swatch(float) green |
| Complex | A phasor: size and angle | @swatch(complex) purple |

These are the colors of the **{theme}** theme, and of the wire along the edge of these pages. Other themes have others. {p:options}

# Settings of an element {#inspector}

Select an element, and the inspector lists its settings. A change takes effect at once. The list depends on the element: a timer has a preset, a relay has a curve.

Some elements also draw what their settings mean. A distance relay shows its zone as a circle, and an overcurrent relay its curve.

The chain button beside a value ties it to a variable instead. {p:bind}

## Changes by right-click

Right-click a gate, an arithmetic element, or a comparison to turn it into another one of its kind.

| Element | You can change |
|---|---|
| AND, OR, XOR, NAND, NOR | The operation, and the number of inputs, up to 16 |
| Add, subtract, multiply, divide, minimum, maximum | The operation, and float or integer |
| Comparisons | Which comparison it makes |

===

![A distance relay in the inspector. The circle is the zone in which it trips.](inspector.png){crop=62 h=5.7}

# Inputs, outputs, and names {#addresses figure}

The board decides what there is to connect. Its config says how many inputs and outputs it has, digital and analog, and what each one is called. Some names are plain, such as `OUT0`. Others say what the pin is for, such as `ESTOP`.

Select an input or output on the sheet, and the inspector lists those names. Pick the one you mean.

## Your own names

**Project Settings** has a page for each kind: **Digital Inputs**, **Digital Outputs**, **Analog Inputs**, and **Analog Outputs**. Each has a row for every pin of the board. Write a name under **Your Name**, and the sheet and the inspector show it in place of the name from the board. Clear it, and the name from the board is back.

Your names belong to the project. They stay when you choose another board. If that board has fewer pins, the inspector marks elements whose pin is missing with *not on this board*.

You can use one input in several places. Other elements on the same page can't share a name. If they do, compiling stops with *Duplicate Alias Error*, and the message says which ones.

> **Debounce** is saved with the project, but nothing on the board uses it yet. To ignore a bouncing contact, put a `TON` timer of about 20 ms behind the input.

===

![Project Settings > Digital Inputs. The names from the board, and two of the project.](settings-inputs.png)

# Pages and tags {#pages}

Split a large circuit over several pages. Click **+** next to the tabs, or press [[Ctrl+T]]. Right-click a tab to rename, duplicate, or close it. All pages compile into one program.

> Closing a page removes it from the project. It isn't just hidden. The last page can't be closed.

## Carrying a signal across

A wire can't leave its page. Use a pair of tags instead:

1. Add a tag of the right type, for example **Bool Tag**.
2. Set its direction to **Send** and type a name.
3. On the other page, add a tag of the same type, set it to **Receive**, and give it the same name.

One sender can have several receivers. The inspector lists them, and a click on **Go to** takes you there.

**Project Settings > Aliases & Tags** lists the tags of the project.

===

![On one page, a level switch sends TANK_FULL.](tag-send.png){w=76}

![On another, the same tag stops the pump.](tag-receive.png)

Arrows in the title tell the two apart: `[TANK_FULL >>]` sends, `[>> TANK_FULL]` receives.

# Regions {#regions}

A region is a frame with a title. It has no effect on the program.

1. Select the elements that belong together.
2. Right-click one of them and choose **Create Region**.
3. Type the title.

The frame fits itself around the selection. With nothing selected, you get an empty frame. Drag its lower right corner to resize it.

To explain a region to the reader, select it and type a **Note** in the inspector. It appears at the foot of the frame.

===

![Two inputs and a gate, in a region called “Safety chain”.](region.png){h=3.4}

## Region, page, or module?

| Use a | When |
|---|---|
| Region | The reader should see what belongs together |
| Page | The sheet no longer fits the screen |
| Module | You need the same thing again |

# What undo covers {#undo}

[[Ctrl+Z]] undoes and [[Ctrl+Y]] redoes. The project file keeps the last 100 steps, so both also work after you open it again. **Options > General & Storage** takes up to 1000.

Undo puts back the whole project as it was before the change. The **History** tab shows all steps and goes to any of them. {p:history}

Undo is off while a recording layer is on. {p:overlay}

===

| Undo covers | Its step |
|---|---|
| Adding, deleting, cutting, pasting | Has the name of what you did |
| Moving, aligning, snapping to the grid | The same |
| Wires, regions, modules | The same |
| Values in the inspector and the **Variables** tab | **Change Settings**, after a short pause |
| Project settings and the board | **Change Settings**, with the next step or save |

Undo doesn't cover the compiler options, the signing keys, and what is on the board.

> Save before a large change. A save stays in the history, however many steps come after it.

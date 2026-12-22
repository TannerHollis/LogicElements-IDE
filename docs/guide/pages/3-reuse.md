# Variables {#variables}

A variable gives a number one place to live. Type it once, use it in any number of elements, and change it in one go.

Open the **Variables** tab of the inspector and click **Add Var**. The value can be a number or a formula that uses other variables. **Result** shows what it comes to; double-click it to copy.

Variables are worked out when you compile. They can't change while the circuit runs. For a value that changes, use a register.

## Scope

A variable belongs to the project, to one page, or to one module. The list at the top left chooses which ones you see. **Auto** follows the tab you're on.

Names start with a letter or an underscore, and contain only letters, digits, and underscores.

===

![The scan rate and the relay setting follow from the line frequency and the transformer.](variables.png){crop=41}

| Formula | |
|---|---|
| Arithmetic | `+` `-` `*` `/` `^` |
| Comparison | `==` `!=` `<` `<=` `>` `>=` |
| Choice | `condition ? a : b` |
| Functions | `abs` `min` `max` `floor` `ceil` `round` `fmod` `sqrt` `cbrt` `pow` `exp` `ln` `log` `log2` `log10` `sin` `cos` `tan` `asin` `acos` `atan` `atan2` |
| Constants | `pi` `e` `true` `false` |

**Import** and **Export** move variables between projects.

# Tying a setting to a variable {#bind}

1. Select the element.
2. Click the chain beside the setting.
3. Choose a variable, or **+ New Variable** to make one on the spot.

The box then shows the name with an `@`, followed by its value. To go back to a plain number, click **×**.

Good candidates are numbers that appear more than once, and numbers that depend on the site: transformer ratios, line frequency, delays agreed with the operator.

===

![The pickup of this relay comes from PICKUP_A, which is 480 A divided by the ratio of the transformer. The curve uses it too.](bound-property.png){crop=53 h=5.6}

# Making a module {#module figure}

A module is a circuit folded into one element. Make one when you need the same logic twice.

1. Select the elements. Leave out the inputs and outputs of the board.
2. Right-click one of them and choose **Create Module**.
3. Type a name.

The IDE looks at the wires that cross the edge of your selection. Each signal becomes a pin of the module, with the type of its wire, and the wires are connected again.

The new module is listed in the catalog under **Project Modules**. Drag it out as often as you like.

Compiling puts a copy of the logic in the program for each module on the sheet. Modules save drawing, not memory.

===

![Before: a latch and a timer.](module-before.png)

![After: the same logic as the module DelayedStart.](module-after.png)

Give each copy an **Alias** in the inspector, so that you can tell them apart.

# Editing a module {#edit-module wide}

![DelayedStart, open in a tab of its own. The tinted sheet means that you're inside a module.](module-editor.png){h=4.5}

===

Double-click a module to open it. Inside, it's an ordinary sheet. The pins of the module are **Port Input** and **Port Output** elements: add one to get another pin. Close the tab when you're done.

Copies of a module are linked. An edit changes all of them, on every page. To change only one, right-click it and choose **Make Unique**. It becomes a module of its own.

A module can contain other modules, but not itself. Compiling reports *Circular module dependency* if it does.

> The menu also has **Unpack Module to Canvas**. It does nothing in this version.

# Parameters {#parameters}

Two copies of a module often differ in one number. Make that number a parameter, and each copy can have its own.

1. Right-click the module and choose **Module Editor**.
2. On the **Parameters** page, add a parameter. Give it a name, a type, and a default.
3. Open the module, select the element that needs the number, and tie its setting to the parameter with the chain button.
4. Select a copy on the sheet. The parameter is now in the inspector like any other setting.

The chain button works there too, so a module can take its delay from a variable of the project.

===

![DELAY_MS has a default of 2000 …](module-parameters.png){crop=52}

![… which you can override in each copy.](module-instance.png){crop=41 h=2.7}

# Modules for other projects {#my-modules}

A module belongs to its project. To have it at hand in all of them, right-click it in the catalog and choose **Save Module to ‘My Modules’**.

**My Modules** is a folder with one file per module. The catalog menu can show the folder, and **Refresh** reads it again after you add a file.

===

| To | Do this |
|---|---|
| Keep a module | Right-click it under **Project Modules** and choose **Save Module to ‘My Modules’** |
| Give it to somebody | Right-click it and choose **Export Module File** |
| Add one that you were given | Copy the `.module.json` file to the **My Modules** folder, then refresh |
| Remove it from the project | Right-click it under **Project Modules** and choose **Delete Module** |

> Deleting a module from the project also deletes every copy on the sheets. The IDE warns you first.

# Writing a block in HDL {#hdl figure}

Counting, choosing, and arithmetic are sometimes clearer as text. An **HDL Block** is an element whose inside you write.

Place one and double-click it. Add the pins, and give each a name and a type. Then use those names in the code.

```c
// Trip when the current stays above
// pickup for five scans.
reg int over;

over = abs(current) > pickup
     ? min(over + 1, 5) : 0;
trip = over >= 5;
```

The code runs from top to bottom once per scan. `reg` makes a value that is kept until the next scan. `retain reg` keeps it through a power cycle too, as for a lockout.

The types are `bool`, `int`, `float`, and `complex`. The LogicElements guide describes the language, and so does **Documentation** in the editor.

===

![The editor, with the pins of the block and its code.](hdl-editor.png)

# Help while you type {#hdl-help figure}

The editor offers names as you type: pins, variables, functions, and keywords. After a dot, it offers the parts of a complex value: `.mag`, `.angle`, `.real`, and `.imag`.

@hdlkeys

===

![Names that fit what you typed.](hdl-completion.png){left=33 zoom=100 crop=42}

![A name that was never declared.](hdl-problems.png){left=33 crop=42}

## Warnings

A warning doesn't stop the block from compiling. This one says *inferred latch*: a name that nobody declared is taken for a value that keeps itself from scan to scan. Check the spelling before anything else.

# Designing a filter {#filter figure}

**Biquad IIR Filter** and **FIR Filter** take coefficients, and nobody types those by hand. Select the filter and open the designer from the inspector.

1. Choose the kind of filter.
2. Check the scan rate. It must be the rate that the circuit really runs at. At any other rate, the cutoff moves in proportion.
3. Set the cutoff.
4. Look at the curve, then click **Apply to Filter**.

An FIR filter also has a number of taps. More taps cut off more sharply, take more time, and delay the signal more. You can copy its coefficients, or paste your own as a list.

The inspector has some of these settings too. When you change one, the IDE calculates the coefficients again. When you type a coefficient yourself, the kind of filter becomes **Custom**, and the IDE leaves your values alone.

> Each tap costs time in every scan. After compiling, check the scan load before you use a long filter.

===

![The designer. The curve is the frequency response of the filter.](filter-designer.png)

# Elements of your own {#custom figure}

If the firmware of your board can do something that the IDE has no element for, describe it, and it appears in the catalog.

Open **File > Project Settings > Custom Nodes** and add one.

- **General & Hardware** has the name, and the function in the firmware that it stands for.
- **Pins** has the inputs and outputs.
- **Properties** has the settings to show in the inspector. The IDE does not send their values to the board yet, so use an input for anything that the function needs to know.

The IDE only writes the call. The function itself has to be in the firmware. The LogicElements guide explains that side.

**Import JSON** and **Export JSON** move an element between projects.

===

![The editor for custom elements.](custom-node.png){crop=74}

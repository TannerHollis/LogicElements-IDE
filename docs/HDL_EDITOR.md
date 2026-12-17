# The HDL editor

An HDL block holds code that describes a small circuit. Double-click a block on the sheet to open its editor. For the language itself, see [HDL language](HDL_BLOCK_GUIDE.md).

![The editor with inputs and outputs on the left, and code on the right](images/hdl-editor-light.png)

## Set up the pins

Use **Add** and **Remove** next to **Inputs** and **Outputs**. Each pin has a name and a type, and you use the name in the code. **Scoped Variables** lists the variables of the project that the code can read.

## Complete names

As you type, the editor lists pins, variables, functions, and keywords that match. After a dot, it lists the parts of a complex value, such as `.mag` and `.angle`.

- Press **Tab** or **Enter** to take the selected name.
- Press **Esc** to close the list.
- Press **Ctrl+Space** to open it yourself.

Inside the parentheses of a function, a hint shows its arguments. To read about a name, rest the pointer on it. To go to its declaration, press **F12** or **Ctrl+click** it.

## Find problems

The editor compiles the code shortly after you stop typing.

![A name that isn't declared, underlined in the code and explained below it](images/hdl-problems-light.png)

- A red underline marks an error. The block doesn't compile.
- A yellow underline marks a warning. The block compiles, but may not do what you expect.

Press **F8** to go to the next problem, and **F7** to check right away.

> A misspelled name gives a warning and not an error, because the compiler takes it for a new variable that keeps its last value. If you see *inferred latch*, check the spelling first.

## Tidy the code

Press **Shift+Alt+F**, or click **Format**. The editor sets the indentation and spacing, and keeps your comments and line breaks. Formatting doesn't change the compiled program, and you can undo it with **Ctrl+Z**.

## Keys

| Key | What it does |
| --- | --- |
| Ctrl+Space | List matching names |
| F12 | Go to the declaration |
| F7 | Check the code |
| F8 | Go to the next problem |
| Shift+Alt+F | Format |
| Ctrl+/ | Turn lines into comments, and back |
| Tab, Shift+Tab | Indent, or remove indentation |
| Ctrl+F | Find |
| Ctrl+H | Replace |
| F3, Shift+F3 | Find the next or previous match |
| Ctrl+G | Go to a line |
| Ctrl+wheel | Change the size of the text |

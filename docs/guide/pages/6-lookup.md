# When something goes wrong {#trouble wide}

| What you see | What it means | What to do |
|---|---|---|
| Two pins don't connect | Their types differ, or both are inputs or both outputs | Compare their colors and shapes. {p:wires} |
| Nothing can be moved or deleted | A recording layer is on | Set **Layer** to **Normal View** |
| The waveform viewer stays empty | No marked signal, no trigger, or old firmware. Its bottom line says which | Upload again, or flash the board. {p:recorder} |
| *Duplicate Alias Error* | Two elements have the same name | Rename one. The message says which |
| *Circular module dependency* | A module contains itself, maybe through another one | Take it out of the inner module |
| *Module instance … is missing its module definition* | The project has lost a module | Delete the element, or add the module again |
| *Bytecode size … exceeds flash slot capacity* | The program is too big for a slot | Optimize with `-O2` or `-Os`, or use a larger board |
| *… which are DISABLED on …* | The board profile says that the firmware lacks that kind of element | Choose another board, or build the firmware with it |
| *Declared scan rate … is too fast for …* | A scan takes longer than the interval | Lower the rate. The message says how far |
| *inferred latch*, in an HDL block | A name that isn't declared | Check the spelling, or declare it with `reg` |
| *CLI executable 'le.exe' not found* | The command line tool is missing | Copy `le.exe` next to `LogicElementsStudio.exe` |
| *No COM ports* | Windows doesn't see the board | Check the cable, since some only carry power. Install the driver of the board, then refresh the list |
| The port doesn't open | Another program may have it | Close other terminals |
| An input reacts late | Its debounce time | Shorten it. {p:addresses} |

# Options {#options}

[[Ctrl+,]] opens them. They belong to this computer, not to the project.

| Page | What's there |
|---|---|
| Autosave | How often, how many to keep, and where they are. {p:files} |
| General & Storage | The user data folder, opening the last project, and the number of undo steps |
| Canvas & Grid | The grid, and how the sheet is drawn |
| Theme & Appearance | Colors |

There are seven themes. All but **Studio Light** are dark. Changing a color gives you a theme of your own, and **Preview Theme Live** shows it on the window behind.

===

![Theme & Appearance.](options-theme.png)

# Every key {#keys wide}

@keys

# Every element {#elements wide}

@elements

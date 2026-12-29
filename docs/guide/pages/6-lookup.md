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
| *The compiler isn't at …*, or *can't be loaded* | The file that you chose has moved, or isn't a compiler | Choose it again, or click **Default**. {p:options} |
| *No serial ports* | The computer doesn't see the board | Check the cable, since some only carry power. On Windows, the board may need a driver. Then refresh the list |
| The port doesn't open | Another program may have it, or you may not use it | Close other terminals. On Linux, add your user to the group `dialout` |
| An input says *not on this board* | The board has fewer pins | Pick another, or change the board. {p:addresses} |

# Options {#options}

[[Ctrl+,]] opens them. They belong to this computer, not to the project.

| Page | What's there |
|---|---|
| Autosave | How often, how many to keep, and where they are. {p:files} |
| General & Storage | The user data folder, opening the last project, the number of undo steps, the compiler, and your name for the history. {p:history} On Linux, also whether the system draws the title bars |
| Canvas & Grid | The grid, and how the sheet is drawn |
| Theme & Appearance | Colors |

**Compiler**, on the second page, is the file that makes the program for the board: `le_compiler.dll`, or `lible_compiler.so` on Linux. The IDE has one inside. When LogicElements has a newer one, choose it with **Browse**, and the line below shows its version. If you replace the file later, the next compile uses the new one. The command line uses the same.

There are seven themes. All but **Studio Light** are dark. Changing a color gives you a theme of your own, and **Preview Theme Live** shows it on the window behind.

===

![Theme & Appearance.](options-theme.png)

# Every key {#keys wide}

@keys

# Every element {#elements wide}

@elements

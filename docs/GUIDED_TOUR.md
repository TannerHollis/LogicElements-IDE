# Guided tour

In about ten minutes, you open a protection circuit, change a relay, compile it, and write a block of your own. You don't need a board.

## Open the example

1. Choose **File > Open Project**.
2. Open `Line_Terminal_Protection.lep` in the `examples` folder.

![The main window with the example project](images/window-light.png)

Read the sheet from left to right. Voltages and currents come in on the left. Phasor elements turn them into sizes and angles. All angles are relative to the voltage of phase A, which **VA Reference** measures. On the right, three distance relays (21) and three time-overcurrent relays (51) decide whether to trip.

- **Catalog**, on the left, holds the elements. Type in the search box to find one, and drag it onto the sheet.
- **Inspector**, on the right, shows the settings of what you select. Its other tabs show the board and the variables.
- **System Log**, at the bottom, shows messages. The tabs next to it hold the disassembly and the command line of the board.

To move around, drag with the middle mouse button, and turn the wheel to zoom. Press **Ctrl+F** to see the whole sheet.

## Change a relay

1. Click **21 Distance (Phase A)**.
2. In the inspector, change **Reach (Zone 1)** from 10 to 8 ohms.

The circle in the inspector shrinks. The relay trips when the measured impedance is inside it.

Set it back to 10 when you're done.

## Compile

Press **F7**. The log shows the size of the program, and **Disassembly (.lebin)** lists its instructions.

The compiler also compares the circuit with the board. The example uses its own profile, which you can see under **Target Board** in the inspector. If a circuit doesn't fit, the log names the limit that it exceeds.

## Write a block

1. In the catalog, search for `HDL`, and drag the block onto the sheet.
2. Double-click the block to open the editor.
3. Add the inputs `current` and `pickup`, both of type `float`, and the output `trip` of type `bool`.
4. Enter the following code:

```c
reg int over;

over = abs(current) > pickup ? min(over + 1, 5) : 0;
trip = over >= 5;
```

![The HDL editor with a list of matching names](images/hdl-completion-light.png)

The editor offers names as you type. Press **Tab** to take one. The line at the bottom tells you whether the code compiles, and how large it is.

Click **OK**. The block now has the pins that you added, and you can connect them.

## Next steps

- Build a complete circuit: [Tutorial 1 in the user manual](USER_MANUAL.md)
- Learn the language: [HDL language](HDL_BLOCK_GUIDE.md)
- Connect a board: [Board profiles and communication](COMMUNICATIONS_BOARD_PROFILES.md)

LogicElements IDE {version}
===========================

Draw control logic, compile it, and send it to a microcontroller.

To start, unpack the whole folder and open LogicElements-IDE.exe. Nothing has to be installed. It runs on 64-bit Windows 10 (version 1809 or later) and Windows 11.

Windows may say that it protected your PC, because the program isn't signed. To run it anyway, choose "More info", then "Run anyway".

Guide:      docs\guide\LogicElements-IDE-Guide.pdf
            https://tannerhollis.github.io/LogicElements-IDE/
Examples:   examples\Line_Terminal_Protection.lep
            examples\Feeder_Relay.lep
            examples\Transformer_Relay.lep
Problems:   https://github.com/TannerHollis/LogicElements-IDE/issues

LogicElements-CLI.exe reads, edits, and simulates projects for scripts and AI agents. "LogicElements-CLI --help" lists what it can do, and the guide has a page on it.

Your settings and backups are in %APPDATA%\LogicElements-IDE. They stay there when you delete this folder or replace it with a newer version.

IMPORTANT: This is an early version. The protection elements aren't certified, and haven't been compared with a commercial relay. Before a circuit controls or protects real equipment, test it on the bench, and keep an independent protection in place.

LogicElements IDE is free software under the GNU General Public License v3.0, without any warranty. The folder "licenses" has the details.

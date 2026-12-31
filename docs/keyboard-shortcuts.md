# Keyboard shortcuts

The keys are WinSCP's (`TNonVisualDataModule::CommanderShortcuts` and `ExplorerShortcuts` in `source/forms/NonVisual.cpp`, and
`NonVisual.dfm`). On macOS *Ctrl* is the Command key and *Alt* is Option; where a Mac uses such a combination for something else there is another
one. The keys that differ are in [`native/ui-qt/keys.h`](../native/ui-qt/keys.h), the others in `main.cpp`. No key may be used twice (the
section `keys` of the end-to-end tests checks that in both interfaces); a new key goes into this table.

## Files and panels

| Command | Commander | Explorer | macOS, where it differs |
|---|---|---|---|
| Open / Edit | F3 / F4 | - / Ctrl+E | |
| Internal editor | Ctrl+Alt+F4 | | |
| Upload, Download, Copy | F5 | Ctrl+T | Explorer: Cmd+K (Cmd+T is New Tab) |
| ... and delete, Move | F6 | Ctrl+M | Explorer: none (Cmd+M minimizes the window) |
| Duplicate / Move To | Shift+F5 / Shift+F6 | - / Ctrl+Alt+M | |
| New directory / New file / New link | F7 / Shift+F4 / Ctrl+Alt+F6 | Ctrl+D / Ctrl+Shift+E / - | |
| Edit link | Alt+F6 | Ctrl+Alt+L | |
| Delete | F8, Delete | Delete | |
| Delete the other way (without the recycle bin, or to it) | Shift+F8, Shift+Delete | Shift+Delete | |
| Rename (in the list: Enter takes the name, Escape does not) | F2, a second click on the name | the same | |
| ... a local directory in the directory tree | the same | | |
| Properties | F9 | Alt+Enter | |
| Directory sizes | Shift+Alt+Enter | Shift+Alt+Enter | |
| Refresh | Ctrl+R | F5 | Explorer: also Cmd+R |
| Parent / root directory | Backspace, Alt+Up / Ctrl+\\ | the same | |
| Home directory | Ctrl+H | Ctrl+H | none (Cmd+H hides the application) |
| Back / Forward | Alt+Left / Alt+Right | the same | |
| Path of the left / right panel | Alt+F1 / Alt+F2 | | |
| Address bar | | Ctrl+L, Alt+D | Cmd+L (Option+D types a character) |
| Open directory / Add bookmark | Ctrl+O / Ctrl+B | the same | |
| Filter | Ctrl+Alt+F (and Ctrl+Alt+I) | the same | |
| Find Files | Alt+F7 | F3 | |
| Hidden files | Ctrl+Alt+H | the same | Cmd+Shift+. as in Finder (Cmd+Option+H hides the other applications) |
| Directory tree | Ctrl+Alt+T | the same | |
| Path from other panel / Explore Directory | Ctrl+. / Ctrl+Alt+E | | |
| Sort by name, extension, date, size, permissions, owner, group | Ctrl+F3 ... Ctrl+F9 | the same | not Cmd+F5 (VoiceOver) |

## Marking

| | Commander | Explorer |
|---|---|---|
| Arrows, Home, End, Page Up, Page Down | move the focus | mark the file they come to |
| Insert | mark, and go to the next one | |
| Space | mark, or no longer | mark (Ctrl+Space: or no longer) |
| Shift and those keys | mark what they pass | the same |
| Ctrl+A / Ctrl+Shift+L / Ctrl+* | all / none / invert | the same |
| Num +, Ctrl++ / Num -, Ctrl+- | by mask / unmark by mask | the same |
| Alt++ / Alt+- | files with the same extension / unmark them | the same |
| Ctrl+Shift+S | restore the selection | the same |
| typing, Ctrl+F | search for a name; Tab goes to the next one | typing |

## Sessions and the rest

| Command | Commander | Explorer | macOS, where it differs |
|---|---|---|---|
| New Tab | Ctrl+T, Ctrl+N | Ctrl+N | Cmd+T, Cmd+N in both |
| Close Tab | Ctrl+Shift+D, Ctrl+W (and Ctrl+Shift+W) | the same | |
| Next / previous tab | Ctrl+Tab / Ctrl+Shift+Tab | the same | with the Control key |
| Reconnect | Ctrl+Shift+R | the same | |
| Open Terminal | Ctrl+Shift+T | the same | |
| Command line / insert the selected names into it | Ctrl+Shift+M / Ctrl+Enter | | |
| In the command line: run / clear and back to the panel / back to the panel | Enter / Escape / Tab | | |
| Console: cancel the command, close / size of the window as its output | Escape / Ctrl+J | the same | |
| Synchronize / Keep up to Date / Synchronize Browsing | Ctrl+S / Ctrl+U / Ctrl+Alt+B | Ctrl+S / Ctrl+U / - | |
| Synchronization checklist: size of the selected / of all directories | Alt+Shift+Enter / Ctrl+Alt+Shift+Enter | the same | |
| Synchronization checklist: Move / Find Move Candidate | F6 / Ctrl+Alt+F6 | the same | |
| Compare Directories / Compare Files | Shift+F2 / Ctrl+Shift+F | | |
| Server information | Ctrl+I | the same | |
| Queue / Process Queue | Ctrl+Q / Ctrl+Shift+Q | the same | Control+Q / Control+Shift+Q (Cmd+Q quits, Cmd+Shift+Q logs out) |
| Session log | Ctrl+L | | |
| Help about the dialog that is open | F1 | the same | |
| Preferences | Ctrl+Alt+P | the same | also Cmd+, |
| Quit | F10 | | Cmd+Q |
| Close the editor | Escape, F10, Ctrl+W | the same | |

## What differs from WinSCP

- Compare Files, Session log and Server information have keys here; WinSCP has no command or no key for them. Compare Files had Ctrl+Shift+D before 0.9.
- Find Files had Ctrl+Alt+F and Open Terminal Ctrl+T before 0.9. None of the keys that have changed does anything that cannot be undone: they open a dialog,
  or close a tab (which asks while transfers run).
- WinSCP's *Open Terminal* (Ctrl+Shift+T) is its console, and *Open in PuTTY* (Ctrl+P) a real terminal. Here Ctrl+Shift+T opens a terminal, and the console is
  Commands > *Open Console*, without a key.
- WinSCP has Ctrl+Num + for the width of the columns and Ctrl+Shift+N for a tab with two local panels. These commands are not here, or have no key.

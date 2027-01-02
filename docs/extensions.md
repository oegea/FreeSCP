# Extensions

An extension is a custom command that somebody else can use, too: a script that says in its first lines what it is called, how it is run and what it wants to know. The format is
[WinSCP's](https://winscp.net/eng/docs/extension). Add one with **Preferences > Commands > Add > Extension...**, from a file or an address; *Configure...* asks for its options. It is run from
*Files > File Custom Commands* or *Commands > Static Custom Commands*, or with its keyboard shortcut.

An extension is a program that runs with your rights. Read it before you add it. One from an address is never installed without asking.

## An example

Save this as `checksum.sh` and add it:

```sh
#!/bin/sh
# @name       Chec&ksums...
# @command    sh "%EXTENSION_PATH%" "%Kind%" !&
# @description Shows the checksums of the selected files
# @flag       ShowResults
# @option     Kind -run dropdownlist "&Algorithm:" "256" "256=SHA-256" "512=SHA-512" "1=SHA-1"

kind="$1"; shift
if command -v shasum >/dev/null; then shasum -a "$kind" "$@"; else "sha${kind}sum" "$@"; fi
```

Remote files are downloaded for it, and sent back if it changes them (not with `@flag RemoteFiles`: it gets their paths then).

## What there is

| Line | What |
|---|---|
| `@name`, `@command` | necessary. The command has the [patterns](https://winscp.net/eng/docs/custom_command) of custom commands (`!`, `!&`, `!/` ...), `%EXTENSION_PATH%`, and `%Id%` for each option |
| `@side` | `Local` (if it is not said) or `Remote`: run on the server |
| `@flag` | `ApplyToDirectories`, `Recursive`, `RemoteFiles`, `ShowResults`, `ShowResultsInMsgBox`, `CopyResults` |
| `@option` | `<id> [-config] [-run] [-site] <kind> "<caption>" "<default>" "<value>"...`, where the kind is `textbox`, `file`, `sessionlogfile`, `dropdownlist`, `combobox`, `checkbox` or `pausecheckbox`; with `-` as the id: `label`, `link`, `group`, `separator`. `-config`: in *Configure...*; `-run`: asked for each time; `-site`: kept for each site |
| `@shortcut`, `@description`, `@homepage`, `@optionspage` | as their names say |
| `@require` | `WinSCP <version>` (the one this FreeSCP is a port of) and `pwsh` can be met. `PowerShell`, `.NET` and `Windows` cannot |
| `@author`, `@version`, `@source` | for the reader |

The lines are comments (`#`, `//`, `;`, `'` or `rem`), or begin with `@`. The first line that is none of these ends them. `^` at the end of a line continues it in the next one.

## What differs from WinSCP

- The command is run by `/bin/sh`. WinSCP's own extensions are for PowerShell and its .NET assembly: they say so, and are not added.
- What is typed into an option, and what comes from the server, is text: `$(...)` in it is not run. It is assigned to a variable before the command, and the command names that. Put quotes around a
  `%Id%` that may have blanks or a `*` in it.
- A command that is a program for another interpreter has to hand the option on as an argument, `sh -c 'echo "$1"' x "%Text%"`: what is written into the program is run by that one.
- A `@side Remote` command with options needs a server whose shell for the account is like `sh` (bash, zsh, dash ...; not csh or fish).
- An option cannot stand in `` !`...` `` or `!?...!`, which are run or asked before the command.
- A default with the password in it (`!P`, `!S`) is not filled in where it would be seen.
- `@shortcut` can be Ctrl and a number, or a letter with two of Ctrl, Alt and Shift. If the key is in use already, it does nothing.
- There is one directory for them: `~/Library/Application Support/FreeSCP/Extensions` on macOS, `~/.local/share/FreeSCP/Extensions` on Linux. A removed extension goes to the recycle bin.
- The names and captions are shown as they are, without translations.

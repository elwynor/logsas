<pre>
      ____                   __      ____      ____
     / __/    _____  _______/ /__   / __/___  / __/__  ___________ ______ __
    _\ \| |/|/ / _ \/ __/ _  (_-<   > _/_ _/ _\ \/ _ \/ __/ __/ -_) __/ // /
   /___/|__,__/\___/_/  \_,_/___/  |_____/  /___/\___/_/  \__/\__/_/  \_, /
                                                                     /___/

                                 version 1.24
                            By: Logicom (Don Arnel)
                    Copyright (c) 2026 Elwynor Technologies
</pre>

# Swords & Sorcery Map Editor, version 1.24

Written by: Don Arnel, Logicom, Inc., 1992-1993
Converted by Elwynor Technologies: Rick Hadsall December 2026
Copyright (C) 2026 Rick Hadsall

This is free software under the GNU Affero General Public License, version 3
or later. See LICENSE.txt. It comes with no warranty.

## Running it

Open `MapEditor.html` in a web browser. That is all. Nothing is installed and
nothing goes over the network. It is meant for Windows 11 with Edge or Chrome,
and should also work on macOS and Linux.

1. Press any key at the title screen.
2. Press `O` to open a map (normally `SAS.MAP`) or `N` to start a new one.
   You can also drag a map file onto the window.

Before you edit the live map, stop the BBS (or work on a copy and put it in
place when the game is down), and keep your own copy somewhere safe.

## Saving

Nothing is written to your map until you save: choose **Save Map** from the
menu, press `Ctrl+S`, or click **Save**. A map saved without changes is
identical to the one you opened.

* **Edge and Chrome** can write the file in place. The first time it would
  overwrite an existing file, the editor makes you save a backup copy first.
* **Other browsers** cannot write to your files. Save downloads the new map,
  and you copy it over the old one yourself. The file you opened is not touched.
* **Get original copy** gives you back the map exactly as you opened it.

After a save, the editor offers to write the legend header file (`SASMAP.H`)
if the legend list changed. The game does not need that file to run.

## The map screen

The top lines show the file, the terrain under the cursor, the legend you are
drawing with, and your position (X, Y and level L). The legend list is on the
right. Y goes up the screen: X=1, Y=1 is the bottom-left corner of the map.

| Key | What it does |
|---|---|
| Arrows | Move the cursor |
| Left Shift + arrows | Draw while moving |
| Right Shift + arrows | Erase while moving |
| Tab / Shift+Tab | Jump right / left five squares |
| PgUp / PgDn | Up / down one screen |
| Ctrl+PgUp / Ctrl+PgDn (or Alt) | Top / bottom of the map |
| Home / End | Left / right edge |
| Ctrl+Home | Bottom-left corner |
| Space | Draw the current legend |
| Delete (or Backspace) | Erase |
| F1 | Help |
| Shift+F1 | Switch between ANSI and ASCII display |
| F2 | Pick a legend from the list |
| F3 | Draw with the legend under the cursor |
| F4 | Edit the legend under the cursor |
| Shift+F5 to Shift+F8 | Load a macro key with the legend under the cursor |
| F5 to F8 | Draw that macro's legend |
| F9 / F10 | Down / up one level |
| Shift+F9 / Shift+F10 | Same, but throw away the changes on this level |
| Esc | Menu |

Going below the bottom level or above the top level creates a new, empty one.

On a Mac or a laptop you may need the `Fn` key for F1 to F10. If the system or
browser grabs a function key, use the buttons under the screen.

### Mouse

Left button draws, right button erases, middle button (or Alt+click) picks up
the legend you click on, and Ctrl+click (Cmd+click) moves the cursor. The wheel
scrolls. You can click the legend list, the menu and the fields on the legend
screen. `Ctrl+Z` and `Ctrl+Y` undo and redo.

## The menu (Esc)

* **Quit/Return To DOS** closes the map. It asks first if you have unsaved work.
* **Edit Current Legend Record**
* **Delete Current Legend Record** removes the terrain type, clears every map
  square that used it and renumbers the rest. It asks first, and undo works.
* **Create New Legend Record** (up to 255)
* **Print Current Map Level**, **Print Legend Table**, **Print Legend File**
  show the printout. You can send it to a printer or save it as a text file.
* **Save Map**

## Legend records

Each terrain type has:

* a title (up to 15 characters);
* two ASCII and two IBM display characters, with colors;
* whether you can move into it, whether it blocks the view, whether it can be
  climbed, and whether it has fire or water;
* a hardness from 1 (very soft) to 5 (very hard);
* the "There is <item list> ..." phrase;
* a description of up to six lines, and an alternate (distant) description of
  up to three lines.

`F10` keeps your changes and `Esc` abandons them. On the display character
fields, `F1`/`F2` change the text color and `F3`/`F4` the background color. To
enter a special character, click it in the character chart below the screen or
type its Alt code. `F9` clears a field, `Insert` switches insert mode, and
`Ctrl+End` cuts off the rest of a line. Titles and descriptions take plain
ASCII text only.

Records that you do not edit are saved exactly as they were.

## New maps

A new map asks for a file name, the game title, the legend file name (left
blank, the map's file name is used) and the X and Y size. X times Y may be no
more than 32767. It starts with a basic set of 25 legend records.

## Differences from the DOS editor

* Changes stay in memory until you save. The DOS editor wrote a changed level
  to disk when you left it, and wrote a legend deletion at once.
* Deleting a legend record and quitting with unsaved work ask you first.
* Undo, redo, mouse drawing and the backup copy are new.
* Printouts go to the browser's print function or to a text file, not straight
  to the printer port.
* Background colors 8 to 15 are shown as their darker versions, as on the DOS
  editor's legend screen.

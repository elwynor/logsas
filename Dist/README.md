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

## WHAT IS SWORDS & SORCERY?

 Swords & Sorcery is a real-time, multi-player fantasy adventure for The Major
 BBS and Worldgroup.  Players see the Chasm of Chaos as a colour map that
 changes as others, townspeople and monsters move about in it.

## GAMEPLAY

 Choose a race and a class (fighter, mage, cleric or thief), then explore,
 fight, cast spells, buy and sell, and gain levels.  Arrow keys walk.  Type ?
 or HELP in the game for help.

## COMMANDS

 ATTACK BELT CAST CLIMB CLOSE COLOR DIVE DRAG DRAW DRINK DROP EAT END EXIT
 FIGHT GET GO HELP HIDE LOOK MOVE NOCK OPEN PLACE PUT QUIT READ READY REDRAW
 REMOVE REST SEARCH SHEATHE SHOOT SHOW STEAL SWAP SWIM TAKE THROW TURN VERBOSE
 WEAR X

 The Sysop has further commands, listed in LOGSAS.DOC.

## MAP EDITOR

 Dist/MapEditor.html edits the world map, SAS.MAP.  Open it in a web browser;
 nothing is installed.  See Dist/MAPEDIT.md.

## INSTALLATION AND CONFIGURATION

 Unzip the archive to your BBS server directory, add the module to your menu,
 set up the MSG file to your liking and start the BBS.  See LOGSAS.DOC.

## MODULE HISTORY

 Swords & Sorcery was written by Don Arnel of Logicom in 1992 and 1993, for
 The Major BBS.  Logicom's last release was version 1.24.

 Elwynor Technologies converted it in December 2026 for Worldgroup 2 DOS,
 Worldgroup 3.2 and The Major BBS v10, with no activation codes, and released
 it as open source.

## LICENSE

 This project is licensed under the AGPL v3. Please see the LICENSE file for
 more details.

## CONTRIBUTING

 We welcome contributions from the community. By contributing, you agree to the
 terms outlined in the CONTRIBUTING file.

## COMPILATION

 This is a Worldgroup 3.2 / Major BBS v10 module. It's compiled using Borland
 C/C++ 5.0 for Worldgroup 3.2. If you have a working Worldgroup 3.2 development
 kit, a simple "make -f LOGSAS" should do it! For Major BBS v10, import this
 project folder in the isv/ subtree of Visual Studio 2026, right click the
 project name and choose build! When ready to build for "release", ensure you
 are building for release.

 This module also supports cross-compilation to the DOS-based Worldgroup 2
 platform using Borland C/C++ 4.52 for DOS. Use the mkv2p.bat file in the
 dev kit to do this: mkv2p LOGSAS.

## PACKING UP

 The Dist folder includes the items to be packaged in each release ZIP, along
 with the DLL built for that system. When unzipped in the BBS server directory,
 it "installs" the module.

<img src="resources/embedonix.jpg" width="64" height="64" align="right" />

# A small dungeon game, and inheritance in C++

This is the code of our video series on inheritance in C++. We build a small turn-based dungeon game for the terminal: a warrior, a rogue, a
mage and two goblins on a board of fifteen by fifteen cells. The game runs on a small engine that is ready-made and knows only two classes. We
write those two and everything that derives from them.

```text
DUNGEON  turn 1    Goal: reach the exit    Score: 0

+------------------------------+   W Warrior  100 HP  (you)
| . . . . . . . # . . . . . . .|   M Mage  70 HP
| . . . . . . . # . . . . . . .|   G Goblin  30 HP
| . . G . . . . # . . . . . . .|   G Goblin  30 HP
| . . . . . . . . . . . . . . .|
| . . . . . . . # . . . . . . .|   Game log
| . . . . . . . # . . . . . . .|   The Warrior enters the dungeon.
| . . . . . . . # . . . . . . .|
| # # # . # # # # # # # . # # #|
| . . . . . . . # . . . . . . .|
| . . . . . . . # . . . . . . .|
| . . . . . . . # . . . . . . .|
| . . . . . . . # . . . . . . .|
| . . W . . . . # . . . . M . G|
| . . . . . . . # . . . . . . .|
| . . . . . . . # . . . . . . .|
+------------------------------+

arrows move, space attacks, q quits
```

## What you need

- Linux or Windows. On Windows 10 and 11 the game runs in the normal console, and also in WSL.
- A compiler for C++20. I use GCC 13 on Ubuntu 24.04. On Windows you can use MinGW-w64.

## Build and play

```sh
cd 3-finished-game
g++ -std=c++20 -Wall -Wextra -o dungeon main.cpp
./dungeon
```

With MinGW on Windows the command is the same, and you start the game with `.\dungeon`.

Pick a hero with its letter. The arrow keys move, Space attacks, and q quits. You win when you go out through the green door in the wall of
the last room, and every enemy that you defeat on the way gives you points. The dungeon is the same for every hero. You can walk around most
of the enemies, but one goblin stands right in front of the door and doesn't leave it, and the mage next to him helps. The game is over when
your hero has no health left. One of the characters is good at hiding, so watch the log.

## The folders

| Folder | What is in it |
| --- | --- |
| `0-start` | only the engine, if you want to type along from the beginning |
| `1-gameobject-and-wall` | the first two classes |
| `2-creature-and-fighters` | the creature, the melee and the ranged fighters |
| `3-finished-game` | everything with `main.cpp`, ready to build |

In the first three folders there is nothing to run yet, because `main.cpp` only comes in the last one. You can still check your classes with
the compiler:

```sh
g++ -std=c++20 -Wall -Wextra -fsyntax-only -x c++ wall.hpp
```

GCC then says that `#pragma once` stands in the main file. That is fine here, because we give it a header on purpose.

## Things to try

- Write a class `Door` that blocks the way only while it is closed.
- Add an archer to the ranged fighters, and one line for it to the roster in `main.cpp`. The engine stays as it is. It has room for six enemies.
- Let the goblin inherit from both the melee and the ranged class. Then create a goblin in a small test program, ask for its health, and
  read what the compiler says.

## License

You can use the code for anything, also in commercial work, and you don't have to credit us. The license is MIT-0, and the full text is in `LICENSE`.

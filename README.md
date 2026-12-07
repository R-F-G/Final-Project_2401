# Final Project: Simulating the Hunt

`Group 169`

Name: Rami Ghannumi (101 317 174)

Partner: Melvin Nwabuisi (101 304 547). Worked Together. He implemented the ghost and hunter functions

This program is a ghost-hunting simulation in C. A ghost and a crew of hunters move through a building loaded from a binary file; the ghost haunts rooms with evidence, and the hunters use devices from a van to find it, report it to a case board, and leave once the ghost is identified, they get too afraid, or dawn arrives. It runs either one turn at a time or with the ghost and each hunter on its own thread, and prints each hunter's exit reason, the ghost the case board identified, and the actual ghost.

## Building and Running

Build the program with:
`make`

Run it with a building file and a crew file, in that order:
`./hunt data/tanglewood.bldg data/society.crew --seed 1`

Options:

- `--seed N` repeats a run exactly; without it every run differs
- `--fear N` sets how afraid a hunter gets before leaving (default 7)
- `--threaded` runs the ghost and each hunter on its own thread
- `--tick N` sets the microseconds each turn takes (at least 1000 when threaded)
- `--watch` prints each record as it is made

To check a run, build and run the tester straight after the program, with the same building (add `--threaded` after a threaded run):
`make tester`
`./tester data/tanglewood.bldg`

To check the building loader against the test buildings:
`make test-bldg`

To delete the build files and recordings:
`make clean`

## Design

Ghost action probability: There is an equal 1/3 chance of idling, haunting or attempt to move.
Ghost turn budget: 200 turns.
Ghost movement: Randomly choose any room thats connected.
Ghost huanting: Randomly choose one of 3 evidence types.

Hunter devices selection: Start at a random index of starting devices then check which is available

Hunter return: return to the van after finding evidence

Evidence persists: Evidence stays in the room after being discovered

Breadcrumb trail: Used a linked-list stack that follows LIFO (Last in, First Out).

**Threads (Part B)**

- Each room has its own mutex, and every room function locks it around the change and its record. The case board has a mutex, and each device type is a counting semaphore taken with `sem_trywait`.
- A thread holds at most one lock at a time, and no lock is held across `record_end_turn`.

## Questions

1. About how long did the project take you (in hours)?
   84 hrs
2. What did you find most difficult, frustrating, or confusing?
   the most difficult thing was Part B for the threaded run. most confusing was getting the correct bits read from the files
3. What did you find most interesting?
   it was finding how all the elements fit together and made the simulation work properly.

## Design Questions

1. **Are the rooms a fixed array of 32, or allocated to the room count? How does each room store its connections? Is the entry kept as an index or as a pointer to its room?**
   The rooms are one array allocated to the room count from the header, not a fixed array of 32, so a small building doesn't waste memory. Each room stores its connections as an array of pointers to its neighbouring rooms, in room order, which matches the print format and lets entities move through a room's connections without knowing the building. The entry is kept as a pointer to its room, so the van and hunters can reach it directly.

2. **How big does the hunter array start, and how much does it grow?**
   The array of hunter pointers starts at 4 and doubles whenever it fills. Doubling keeps the number of grow steps small (30 hunters only grow it 3 times). Growing allocates a bigger array, copies the pointers over and frees the old one, because `realloc` isn't allowed, and each hunter is still allocated only once.

3. **Does evidence stay in a room once a hunter has found it?**
   Yes, it stays. Finding evidence doesn't change the room, so another hunter with the same device can find it too, which gives more chances to collect all three kinds.

## Bonus Tasks

**Worksheet and Building Generator.** The completed worksheet is in `2401_fp_worksheet.pdf`. `generate.c` is a separate program, not part of `hunt`, that writes a `.bldg` file.
Build and run it with:
gcc -std=c17 -Wall -Wextra -o generate generate.c
./generate out.bldg # a 32-room building (entry in room 5, loops, a 23-character name)
./generate tiny.bldg tiny # the 4-room tiny.bldg from the worksheet
Check a generated building with `./test_bldg out.bldg`.

## Credits

None

## Certification

I/we did not use AI to generate any of the code for this project, and did not give any part of the
specification or provided code to an AI system or post it online (yes/no)

: No, we did not use AI to generate any of the code for this project, and did not give any part of the
specification or provided code to an AI system or post it online

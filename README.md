# CS 300: Data Structures and Algorithms

Portfolio artifacts from SNHU CS 300. This repository holds two pieces of work from the ABC University (ABCU) advising assistance program:

- **Project One** — the runtime and memory analysis comparing a vector, hash table, and binary search tree for the advising program, with pseudocode and a recommendation.
- **Project Two** — the working C++ program that loads the course data, sorts it, and prints the Computer Science course list in alphanumeric order, plus looks up any single course and its prerequisites.

Together these show the planning and the build for the same problem: picking the right data structure, then coding it.


## CS 499 Capstone Enhancement: Algorithms and Data Structures

This program is the algorithms and data structures artifact in my [CS 499 ePortfolio](https://michaelmiller5.github.io/). The full narrative is on the [Algorithms and Data Structures page](https://michaelmiller5.github.io/algorithms.html).

| Folder | Contents |
|---|---|
| [`Original`](Original) | `ProjectTwo.cpp` as submitted in CS 300, with the course data file |
| [`Enhanced`](Enhanced) | The enhanced `ProjectTwo.cpp`, the course data file, and `test_invalid_data.csv` for demonstrating validation |

**What changed in the enhanced version**

- **Custom hash table** (separate chaining, FNV-1a hashing, prime-sized resizing at a 0.75 load factor) for O(1) average course lookups, replacing an O(n) linear search.
- **Custom AVL tree** for sorted output in O(n) by in-order traversal, replacing a full copy and re-sort on every request. The tree stores pointers to the hash table's records, so each course is stored once.
- **Prerequisite graph:** a new menu option prints a course's full prerequisite chain in a valid order using depth-first search (O(V + E)), and circular prerequisites are detected and rejected at load time.
- **Benchmark:** a menu option times the original vector design against the new structures on 10,000 generated courses (about 200 times faster lookups and 10 times faster sorted output in a release build; AVL height 14 with sorted input).
- **Cleanup:** loading is split into read, validate, and cycle-check steps; course numbers are normalized to uppercase at load time; menu options are named constants.

**Build and run:** compile `Enhanced/ProjectTwo.cpp` as C++14 or later (for example, `g++ -std=c++14 -O2 ProjectTwo.cpp -o planner`, or add it to an empty Visual Studio project and build in Release). Choose option 1 and enter `CS 300 ABCU_Advising_Program_Input.csv`, or `test_invalid_data.csv` to see the validation messages.

## Reflection

**What was the problem you were solving in the projects for this course?**

ABC University's advising department needed a program to help advisors look up Computer Science courses for students. It had to read a file of courses and prerequisites, print the full catalog in alphanumeric order, and look up any single course to show its title and prerequisites. Project One was the planning stage, where I designed the pseudocode and analyzed which data structure fit the job. Project Two was building the actual command-line program.

**How did you approach the problem? Consider why data structures are important to understand.**

I designed the same set of operations across three data structures, a vector, a hash table, and a binary search tree, and ran a Big O analysis on each. That comparison is the whole reason data structures matter: the structure you pick decides how fast each operation runs and how much memory the program uses. For a small course catalog that gets loaded once and read often, I chose the vector, since the one-time sort when printing is cheap at that size and the implementation is the simplest to maintain. Thinking through the structures up front meant I was not guessing about performance once I started coding.

**How did you overcome any roadblocks you encountered while going through the activities or project?**

The roadblock that kept coming up in the labs was a build error where the compiler could not find the CSVparser header, which threw dozens of cascading errors off a single missing file. I learned to place the header in the same folder as the source file before building, which resolved it every time. For Project Two the requirement was to drop the CSVparser dependency entirely, so I rebuilt the file reading myself with standard string and stream handling. When the finished program could not open the data file at runtime, I traced it to the working directory and used the full file path to confirm the file-reading logic itself was correct.

**How has your work on this project expanded your approach to designing software and developing programs?**

It pushed me to plan before I code. Writing the pseudocode and doing the runtime analysis first meant that by the time I opened the IDE, I already knew the data structure, the functions I needed, and the tradeoffs I was accepting. I now think about the cost of an operation and the shape of the data before writing it, rather than making something work and worrying about performance afterward.

**How has your work on this project evolved the way you write programs that are maintainable, readable, and adaptable?**

I kept each function to a single job, loading the file, sorting and printing the list, and looking up one course, which makes the code easier to read and change. I validated the input so malformed records are rejected instead of corrupting the data structure, used clear camelCase names, and wrote comments that explain why a piece of code exists rather than restating the obvious. Because the responsibilities are separated, swapping the vector for a different structure later would only touch the load and print functions instead of the whole program.

## Copyright

Copyright (c) 2026 Michael Miller. All rights reserved.

This code is shared publicly for portfolio review only. No license is granted to copy, modify, or redistribute it.

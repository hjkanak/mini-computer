# Mini Computer

A small computer built from scratch in C++17. It has its own programming
language, a compiler, a processor with a vector unit, paged memory, and a
tiny operating system that runs several programs at the same time.

## How it works

A program travels through four parts:

1. **Compiler** reads a program written in the language below and turns it
   into bytecode, a list of 4-byte instructions.
2. **Loader** puts the bytecode and the initial data into memory.
3. **Processor** repeats three steps: fetch an instruction, decode it,
   execute it.
4. **Operating system** gives every program its own processor and its own
   memory, switches between the running programs, and reads new programs
   from a shell while the others keep running.

When a program ends, its data memory is written to a file.

## Building and running

### Requirements

- `g++` with C++17 support
- `make`
- Linux, macOS or WSL (the shell uses POSIX calls)

### Build

    make

This creates the `mini_computer` executable in the project folder.
`make clean` removes it together with the `build/` folder.

### Run programs

Give the programs on the command line. A data file is attached to a
program with a colon:

    ./mini_computer programs/array_sum.txt:programs/array_sum.data.byte

    [os] process 1 (programs/array_sum.txt) started on processor 0
    [os] process 1 (programs/array_sum.txt) finished, memory written to programs/array_sum.data.out.byte

The final data memory is in `programs/array_sum.data.out.byte`:

    05 00 00 00
    0A 00 00 00
    14 00 00 00
    1E 00 00 00
    28 00 00 00
    32 00 00 00
    96 00 00 00

The first six lines are the input (5 numbers: 10, 20, 30, 40, 50), the last
line is the sum, 150 (`0x96`).

Several programs can be given at once and run at the same time. Programs
without a data file work too:

    ./mini_computer programs/print_demo.txt programs/print_demo.txt

The two programs take turns, and what they print is written to
`simulation.log`:

    Process 1: x1 : 0x5
    Process 1: x1 : 0x4
    Process 1: x1 : 0x3
    Process 2: x1 : 0x5
    Process 2: x1 : 0x4
    Process 2: x1 : 0x3
    Process 1: x1 : 0x2
    ...

The log is appended to, so delete it if you want a fresh one. If more
programs are given than there are processors (4), the extra ones wait and
start as soon as a processor is free.

The exit status is 0 when every program ran to completion and 1 when a
program could not be compiled, could not be loaded or stopped with an
error. Errors are reported with the line of the source that caused them.

### Use the shell

Without arguments the program starts a shell:

    ./mini_computer

    $ programs/sum_of_n.txt
    [os] process 1 (programs/sum_of_n.txt) started on processor 0
    $ programs/array_sum.txt programs/array_sum.data.byte
    [os] process 2 (programs/array_sum.txt) started on processor 0
    $ exit
    [os] shell closed, waiting for the running programs

Every line is `<program> [data file]`, here the data file is separated by a
space. The shell does not wait for the programs, they keep running while
you type. `exit` (or the end of the input, Ctrl-D) stops the shell and the
simulator ends when the programs that are still running are done.

### Files that are created

| File | Content |
|---|---|
| `program.byte` | bytecode of the program that was compiled last |
| `<data>.out.byte` | final data memory of a program that had a data file |
| `<program>.out.byte` | final data memory of a program without a data file, only if it wrote to memory |
| `simulation.log` | everything written by `print` |

### Run the tests

    make test

This builds and runs the unit tests (compiler, processor, memory) and then
runs every sample program and checks the files it writes against the files
in `tests/expected/`.

## The machine

### Processor

The machine has 4 processors. Each one has

- 256 integer registers `x0` to `x255`, 32 bits each,
- 32 vector registers `v0` to `v31`, 8 numbers of 32 bits each,
- a program counter,
- four flags: Z (zero), N (negative), C (carry) and V (overflow).

A processor runs one program at a time. The operating system lets the
running programs take turns, 10 instructions each, round robin. When more
programs are started than there are processors, the extra ones wait until
a processor is free.

### Instructions

Every instruction is 4 bytes: `opcode | dest | src1 | src2`. The opcode
tells what to do, the other three bytes are register numbers, constants or
the distance of a jump. The meaning of every opcode is listed in
`include/isa.hpp`. The compiler adds a halt instruction at the end of every
program, a halt stops the processor.

### Memory

The physical memory is 8192 bytes, cut into 16 frames of 512 bytes.
Frame 0 is reserved and never used.

Every program sees its own logical memory, made of

- an instruction space of 1024 bytes (up to 256 instructions),
- a data space of 4096 bytes.

Both spaces are cut into pages of 512 bytes. A page table maps every page
of a program to a frame. The instruction pages and the first data pages are
mapped when the program is loaded, further data pages are mapped the first
time the program touches them. When a program ends, its frames are given
back. If there is no free frame left, the program that asked for one is
stopped.

Memory is addressed in bytes. A number takes 4 bytes, least significant
byte first.

### Files

`.byte` files hold bytes as text, four bytes per line, in hex:

    05 00 00 00
    0A 00 00 00
    FF FF FF FF

The compiler writes the bytecode of the program to `program.byte`. The
initial data of a program is read from a `.byte` file, and its final data
memory is written to a new file next to it: `array.data.byte` becomes
`array.data.out.byte`. A program started without a data file writes to
`<program>.out.byte`, but only if it changed its memory.

`print` writes to `simulation.log`.

## The language

A program is a plain text file with one statement per line.

### Basics

- **Integer registers:** `x0` to `x255`. Each holds a 32-bit number.
- **Vector registers:** `v0` to `v31`. Each holds 8 numbers of 32 bits.
- **Constants:** whole numbers from 0 to 255.
- **Comments:** everything after a `%` on a line is ignored.
- **Blank lines** are ignored.

### Assigning a constant or a register

    x1 = 25
    x1 = x2

### Arithmetic

    x1 = x2 + x3
    x1 = x2 - 10
    x1 = x2 * x3
    x1 = x2 / x3

The left side is the destination register. The first operand is always a
register. The second operand is either a register or a constant. The
numbers are signed 32-bit integers, `+`, `-` and `*` wrap around when the
result does not fit, `/` rounds towards zero. Dividing by zero stops the
program.

### Flags

Every addition and subtraction updates four flags, which conditional jumps
use:

| Flag | Name | Set to 1 when |
|---|---|---|
| Z | Zero | the result is 0 |
| N | Negative | the top bit of the result is 1 |
| C | Carry | addition: the unsigned result is smaller than an input. Subtraction: operand 1 is greater than or equal to operand 2 (as unsigned numbers) |
| V | Overflow | addition: both inputs have the same sign but the result has a different sign. Subtraction: the inputs have different signs and the result has the sign of operand 2 |

Multiplication and division do not change the flags. A common trick is to
subtract two registers only to set the flags and then jump on them.

### Memory access

Square brackets mean "the memory at this address":

    x1 = [x2]      % read the number at the address held in x2 into x1
    [x2] = x1      % write x1 to the address held in x2
    x1 = [40]      % read the number at address 40
    [40] = x1      % write x1 to address 40

A constant address is at most 255. Higher addresses are reached through a
register.

### Labels and jumps

A label marks a position in the program. A label

- starts with `.` followed by letters and digits only,
- must be the very first character of its line (no spaces before it),
- is alone on its line (a comment is fine).

A jump moves execution to a label, either always or only when a flag
condition holds. It is written `B` plus a condition suffix:

    .loop
    x1 = x1 - 1
    BNE .loop      % jump back to .loop while the result is not zero

| Suffix | Jumps when | Meaning |
|---|---|---|
| `AL` | always | unconditional |
| `EQ` | Z is 1 | equal |
| `NE` | Z is 0 | not equal |
| `CS` | C is 1 | unsigned higher or same |
| `CC` | C is 0 | unsigned lower |
| `MI` | N is 1 | negative |
| `PL` | N is 0 | positive or zero |
| `VS` | V is 1 | overflow |
| `VC` | V is 0 | no overflow |
| `HI` | C is 1 and Z is 0 | unsigned higher |
| `LS` | C is 0 or Z is 1 | unsigned lower or same |
| `GE` | N equals V | signed greater or equal |
| `LT` | N differs from V | signed less than |
| `GT` | Z is 0 and N equals V | signed greater than |
| `LE` | Z is 1 or N differs from V | signed less or equal |

A label can be at most 128 instructions before or 127 instructions after
the jump that uses it.

### Vectors

A vector register holds 8 numbers, and one instruction works on all 8 at
once.

    v3 = v1 + v2     % v3[i] = v1[i] + v2[i], for i = 0 to 7
    v3 = v1 - 5      % subtract 5 from every element
    v3 = v1 * x4     % multiply every element by the value in x4

- Allowed operators are `+`, `-` and `*`.
- The first operand is always a vector register.
- The second operand is a vector register, an integer register or a constant.
- Vector operations do not change the flags.

Vectors can also be loaded from and stored to memory. This moves 8
consecutive numbers (32 bytes) starting at the given address, and leaves
the address register unchanged:

    v1 = [x2]        % load 8 numbers starting at the address in x2
    v1 = [32]        % load 8 numbers starting at address 32
    [x2] = v1        % store the 8 numbers starting at the address in x2
    [32] = v1

The address does not have to be a multiple of 32, which makes it easy to
read a window that slides over an array by 4 bytes at a time.

### Printing

    print x1

Writes a line like `Process 3: x1 : 0x1A` to `simulation.log`: the id of
the process that printed, the register and its value in hex.

### Older memory statements

`Read x1, 0` and `Write x1, 0` (the address is a constant) are accepted and
are the same as `x1 = [0]` and `[0] = x1`.

### Example

Sum an array whose size is stored at address 0 and whose numbers follow
from address 4. The result is stored after the last number.

    x1 = 0           % index
    x2 = 0           % sum
    x3 = 0           % current address
    x4 = [x3]        % read the size of the array
    .loop
    x15 = x1 - x4    % compare index with size
    BEQ .exit        % all numbers added, so stop
    x3 = x3 + 4      % move to the next number
    x6 = [x3]        % load it
    x2 = x2 + x6     % add it to the sum
    x1 = x1 + 1      % count it
    BAL .loop
    .exit
    x3 = x3 + 4      % the address after the last number
    [x3] = x2        % store the result

More programs are in `programs/`: a sum of fixed numbers, a complex
multiplication, a 3x3 determinant, an array addition and a FIR filter that
use vectors, and a program that prints.

## Operating system

- **Loader** compiles a program, writes `program.byte`, reads it back with
  the data file, and installs both in the pages of a new process.
- **Scheduler** keeps the ready processes (one per processor) and the
  waiting ones. Every round, each ready process runs for a time slice. A
  process that halts is removed, its output is written, its frames are
  freed and the oldest waiting program takes its place.
- **Shell** reads commands from standard input without blocking, so
  programs keep running while the user types. `<program> [data]` starts a
  program and `exit` stops reading commands, programs that are still
  running finish.

## Project layout

    include/          header files of every module
    src/main.cpp      command line entry point
    src/compiler/     parser and two-pass assembler
    src/cpu/          processor and arithmetic unit
    src/memory/       physical memory, paging, .byte files
    src/os/           loader, scheduler, shell, console
    programs/         sample programs and their data
    tests/            unit tests and end-to-end tests

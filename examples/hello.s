# a0-a5 - parameters to linux function services
# a7 - linux function number
#

.equ STDOUT, 1
.equ SYS_WRITE, 64
.equ SYS_EXIT, 93
.equ HELLOWORLD_LENGTH, 13

.global _start      # Provide program starting address to linker

# Setup the parameters to print hello world
# and then call Linux to do it.

_start: addi  a0, x0, STDOUT
        la    a1, helloworld # load address of helloworld
        addi  a2, x0, HELLOWORLD_LENGTH
        addi  a7, x0, SYS_WRITE
        ecall                # Call linux to output the string

# Setup the parameters to exit the program
# and then call Linux to do it.

        addi    a0, x0, 0   # Use 0 return code
        addi    a7, x0, SYS_EXIT
        ecall               # Call linux to terminate the program

.data
helloworld:      .ascii "Hello World!\n"

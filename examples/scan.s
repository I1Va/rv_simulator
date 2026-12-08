.equ STDIN, 0
.equ STDOUT, 1
.equ SYS_READ, 63
.equ SYS_WRITE, 64
.equ SYS_EXIT, 93
.equ BUFFER_SIZE, 16
.equ PROMPT_LENGTH, 7
.equ DECIMAL_BASE, 10
.equ ASCII_NEWLINE, 10
.equ ASCII_ZERO, 48
.equ TIMES_EIGHT_SHIFT, 3
.equ TIMES_TWO_SHIFT, 1

.section .data
buffer:     .space BUFFER_SIZE
out_buf:    .space BUFFER_SIZE
prompt:     .asciz "Enter: "

.section .text
.global _start

_start:
    # 1. Print Prompt
    li a7, SYS_WRITE          # sys_write
    li a0, STDOUT           # stdout
    la a1, prompt
    li a2, PROMPT_LENGTH
    ecall

    # 2. Read Input
    li a7, SYS_READ          # sys_read
    li a0, STDIN
    la a1, buffer
    li a2, BUFFER_SIZE
    ecall

    # 3. ASCII to Integer (atoi) using Addition Loop
    mv t0, a0          # t0 = bytes read
    la t1, buffer
    li s1, 0           # s1 = cumulative result (n)
    li t3, DECIMAL_BASE          # multiplier

parse_loop:
    lb t4, 0(t1)
    li t5, ASCII_NEWLINE          # newline check
    beq t4, t5, end_parse
    addi t4, t4, -ASCII_ZERO   # ASCII to digit
    bltz t4, end_parse

    # Multiplication: s1 = s1 * 10 (without 'mul')
    # Using: (s1 << 3) + (s1 << 1)  => 8x + 2x = 10x
    slli t5, s1, TIMES_EIGHT_SHIFT
    slli t6, s1, TIMES_TWO_SHIFT
    add s1, t5, t6
    add s1, s1, t4     # Add current digit

    addi t1, t1, 1
    j parse_loop

end_parse:
    # 4. Integer to ASCII (itoa) using Subtraction Loop
    la a1, out_buf
    addi a1, a1, BUFFER_SIZE - 1    # Start at end of buffer
    li t0, ASCII_NEWLINE          # newline
    sb t0, 0(a1)
    
    mv t4, s1          # t4 = value to convert
    li s2, 0           # digit counter

convert_loop:
    addi a1, a1, -1
    # Remainder and Division without 'rem'/'div'
    # We subtract 10 repeatedly to find the digit
    li t5, 0           # t5 = quotient
    mv t6, t4          # t6 = temporary remainder
find_digit:
    li t2, DECIMAL_BASE
    blt t6, t2, store_digit
    addi t6, t6, -DECIMAL_BASE
    addi t5, t5, 1
    j find_digit

store_digit:
    addi t6, t6, ASCII_ZERO    # Convert remainder to ASCII
    sb t6, 0(a1)
    mv t4, t5          # Update n with quotient
    addi s2, s2, 1
    bnez t4, convert_loop

    # 5. Write Result
    li a7, SYS_WRITE
    li a0, STDOUT
    # a1 is already pointing to the start of our string
    addi a2, s2, 1     # length = digits + newline
    ecall

    # 6. Exit
    li a7, SYS_EXIT
    li a0, 0
    ecall

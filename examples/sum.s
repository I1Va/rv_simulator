.equ SYS_EXIT, 93
.equ SUM_UPPER_LIMIT, 10

.section .text
.globl _start

_start:
    li x5, SUM_UPPER_LIMIT
    li x6, 0        
    li x7, 1        

loop:
    bgt x7, x5, end 
    add x6, x6, x7  
    addi x7, x7, 1  
    j loop          

end:
    li a7, SYS_EXIT
    li a0, 0        
    ecall           
    
    
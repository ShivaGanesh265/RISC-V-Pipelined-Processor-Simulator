.data
# Define an array of 16 integers (4 bytes each)
array: 
    .word 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16

.text
main:
    la   x10, array      # x10 = Base Address of Array
    addi x11, x0, 16     # x11 = Array Size (16 elements)
    
    addi x20, x0, 0      # x20 = Sum (Accumulator)
    addi x5, x0, 0       # x5  = Loop Index i

    # -----------------------------------------------------------
    # PASS 1: Fill the Cache
    # -----------------------------------------------------------
loop_1:
    beq  x5, x11, reset  # if i == 16, go to reset
    
    # Calculate Address: addr = base + (i * 4)
    slli x6, x5, 2       # x6 = i * 4
    add  x7, x10, x6     # x7 = Address of array[i]
    
    # Load Data (The Cache Test)
    # If Words/Line = 4:
    # i=0 -> MISS (Fetches 0,1,2,3)
    # i=1 -> HIT
    # i=2 -> HIT
    # i=3 -> HIT
    # i=4 -> MISS (Fetches 4,5,6,7)
    lw   x8, 0(x7)       
    
    add  x20, x20, x8    # sum += array[i]
    addi x5, x5, 1       # i++
    jal  x0, loop_1      # continue

    # -----------------------------------------------------------
    # RESET: Prepare for Pass 2
    # -----------------------------------------------------------
reset:
    addi x5, x0, 0       # Reset i = 0
    # Note: We do NOT clear the cache. Data is still there!

    # -----------------------------------------------------------
    # PASS 2: Verify Hits
    # -----------------------------------------------------------
loop_2:
    beq  x5, x11, end    # if i == 16, finish
    
    slli x6, x5, 2       # x6 = i * 4
    add  x7, x10, x6     # x7 = Address
    
    # Load Data AGAIN
    # Since we just accessed these, they should ALL be HITS
    # assuming the cache is large enough to hold 16 integers (64 bytes).
    lw   x8, 0(x7)       
    
    add  x20, x20, x8    # sum += array[i]
    addi x5, x5, 1       # i++
    jal  x0, loop_2

end:
    nop
The stack must be at least 128 words since ``configUSE_TASK_FPU_SUPPORT=2`` requires 84 words
already.

The calls to ``ps7_init`` were removed since QEMU loads at 0x100000, loads from the vector
table  ``FreeRTOS_asm_vectors.S`` to ``_boot`` (in ``libxil.a``) which calls ``_start`` 
(from ``libxil.a``) which clears the BSS and launches ``main()``.

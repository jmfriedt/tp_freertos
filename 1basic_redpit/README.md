# FreeRTOS on the Red Pitaya Zynq 7010

The stack must be at least 128 words since ``configUSE_TASK_FPU_SUPPORT=2`` requires 84 words
already.

The calls to ``ps7_init`` were removed since QEMU loads at 0x100000, loads from the vector
table  ``FreeRTOS_asm_vectors.S`` to ``_boot`` (in ``libxil.a``) which calls ``_start`` 
(from ``libxil.a``) which clears the BSS and launches ``main()``.

## Compile

``make`` ends with
```
  SIZE output/main.elf
arm-none-eabi-size output/main.elf
   text    data     bss     dec     hex filename
  38266    1652  154416  194334   2f71e output/main.elf
```

## Execute

Assuming the Debian package ``qemu-system-arm`` is installed, then
```
$ make qemu
qemu-system-arm -M xilinx-zynq-a9 -m 1024 -serial mon:stdio -nographic -kernel output/main.elf

UART test
BSS full check... BSS ALL ZERO
DDR OK
malloc OK

GIC OK
test1...
test2...
test3...
before xTaskCreate
p1 OK
p2 OK
p3 OK
p4 OK
memset OK
GIC write OK
calling xTaskCreate...
xTaskCreate returned: 1
after xTaskCreate
ABCD
starting scheduler...
```
executes FreeRTOS on the emulator.

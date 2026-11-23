# func_001F1218 has two identical plain-record reader blocks. Both plain
# paths enter the second copy. The first copy now handles the class reader's
# 16-bit state transfer. Other unknown opcodes keep the retail no-op.
j plain_reader
nop
wide_dispatch:
addiu $v0, $v1, -22
bne $v0, $zero, unknown
lbu $v0, 0x29($sp)
lbu $v1, 0x28($sp)
sll $v0, $v0, 8
j set_state_and_restart
or $v1, $v1, $v0
unknown:
j finish_record
nop

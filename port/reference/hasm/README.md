# First C versions of HASM routines (not built)

Register-by-register translations of some routines from soul-re's `HASM_2.s`,
kept for comparison with the MIPS. The game uses the versions in
`port/src/hasm`, which `port/tests/native/hasm.c` checks against the recompiled
assembly. `ApplyMatrix_S` has no other C version; the game does not call it.

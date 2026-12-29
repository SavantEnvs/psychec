Dropped target `fuzz_sema` (upstream bug): the harness runs `Compilation::computeSemanticModel` on a parsed
tree, the only public way into the semantic stages. `TypeCanonicalizer::canonicalizeTypes()`
(C/sema/TypeCanonicalizer.cpp:57) calls `SemanticModel::dropType` (C/sema/SemanticModel.cpp:125), which
destroys a `Type` whose `TypeImpl` was allocated as a derived impl: ASan `new-delete-type-mismatch`
(32 bytes allocated, 4 freed) on essentially every input with a declaration. `cnip` without `-fsyntax-only`
hits the same crash. `crash-basic` is the smallest input (3 option bytes + `int x = 1; ...`).
Build it with the same flags as `fuzz_parse` in mayhem/build.sh.

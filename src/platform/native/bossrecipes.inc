    {"bosses", GateFixes,
     R"(# Mecha-Bandicoot's charged shot (COM_CORTEX_CHARGED_SHOT_DEFAULT): at the place it was fired at it blows up, as it does on the
# ground there, instead of starting again (fixes.cpp's ChaseTolerance has it arrive)
file Levels\Earth\Hub\bossarea.rm2
settarget 3563 5 0 3
settarget 3567 8 1 1                 # COM_CORTEX_CHARGED_SHOT_SPUN_INTO: with no Mecha-Bandicoot near it blows up, not left hanging (1265, "ERROR")
# N. Tropy (COM_N_TROPY_PHASE_1): coming in and getting up he's given animation 0, which he hasn't (the T-pose): his 15, looped
file Levels\Ice\HighSeas\gpa12.rm2
setarg 4539 1 0 3 0 8177
setarg 4539 1 0 3 5 4294967055
setarg 4539 2 3 1 0 16369
setarg 4539 2 3 1 5 4294967055
)"},

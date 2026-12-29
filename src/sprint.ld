/* Image offsets in the 1.09 eboot, as in game.ld. */
g_PadVt = 0x5370430;      /* the controller that listens to the pad */
g_DashTime = 0x5127b48;   /* 0.4: how long the button is held for a sprint */
g_GameData = 0x553b130; g_Radian = 0x492624c;
SECTIONS
{
  . = 0x200b0e0;                       /* 34 more play-log writers nothing calls, up to 0x200c5c0 */
  .text : { *(.text .text.*) *(.rodata .rodata.*) }
  ASSERT(. <= 0x200c5c0, "code does not fit")
  . = 0x56d3f50;                       /* behind game.ld's state */
  .bss (NOLOAD) : { *(.bss .bss.* COMMON) }
  ASSERT(. <= 0x56d3f80, "state does not fit")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.data*) }
}

/* Image offsets in the 1.09 eboot (address in memory = 0x400000 + offset on a PS4). */
g_GameData = 0x553b130;   g_ListDirty = 0x5580c50;  g_NextSound = 0x5595468; g_NextFlagA = 0x553ea18; g_NextFlagB = 0x553ea1b;
g_DiscardVt = 0x5345ad0;  g_WidgetUpdate = 0x1bf2750; g_PlayerHudCtor = 0x1bf34e0; g_Child = 0x1adb220; g_SetImage = 0x1ad9ab0;
g_ItemOfHandle = 0x1a89070; g_GoodsVariant = 0x17c9ea0; g_ItemImage = 0x1ad2dc0; g_KeyPressed = 0xf91c60;
g_RowDraw = 0x1c5ec30; g_ItemCopy = 0x1c5da00; g_Discard = 0x1b5cde0; g_DiscardDialog = 0x1c05030; g_GoodsRow = 0x1f1e3d0;
g_GemCount = 0x1c88800; g_DiscardGrey = 0x1ba2ec0; g_Text = 0x1ae8cc0; g_AddLine = 0x1b4c9a0; g_Job = 0x195db60; g_YesNo = 0x1c1ed10; g_Chain = 0x1c1a070;
g_SquareButton = 0x1ae1340; g_AddButton = 0x1ad5730; g_New = 0x2bbe9a8; g_Delete = 0x2bbe588;
g_AfterLine = 0x1ba14d3; g_Heap = 0x53e7320; g_MemoryFileVt = 0x513c3c0;
g_MakeString = 0x5c700; g_Release = 0x5a4c0; g_ReadHeader = 0x108c0; g_RunLine = 0x1ba2d8a; g_ItemPopup6 = 0x1ba0e76; g_DisplayEnabled6 = 0x1ba6406; g_ReturnAction8 = 0x1ba9b08;
g_SortList = 0x1c60530; g_SortValue = 0x1c5e120; g_TabTitle = 0x1c69700; g_SaveSlot = 0x156aa50; g_LoadSlot6 = 0x156b976;
g_FillTabs6 = 0x1c81456; g_ShowDetails = 0x1b13a10; g_SecondDetails = 0x1c69d70;
SECTIONS
{
  . = 0x20079a0;                       /* 87 play-log writers nothing calls, up to 0x200b020 */
  .text : { *(.switches) *(.text .text.*) *(.rodata .rodata.*) }
  ASSERT(. <= 0x200b020, "code does not fit")
  . = 0x56d3100;                       /* the data segment's unused tail; bbport's own values start at 0x56d3f80 */
  .bss (NOLOAD) : { *(.bss .bss.* COMMON) }
  ASSERT(. <= 0x56d3f50, "state does not fit")   /* sprint.ld's follows */
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.data*) }
}

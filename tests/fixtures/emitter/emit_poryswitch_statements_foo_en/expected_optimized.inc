MapScripts::
	map_script MAP_SCRIPT_ON_FRAME_TABLE, MapScripts_MAP_SCRIPT_ON_FRAME_TABLE
	.byte 0

MapScripts_MAP_SCRIPT_ON_FRAME_TABLE:
	map_script_2 VAR_TEMP_0, 0, MyNewCity_OnFrame_0
	map_script_2 VAR_TEMP_0, 1, MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1
	.2byte 0

MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1:
	lock
	msgbox MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1_Text_0
	release
	return


MyScript::
	lock
	release
	return


MyMovement:
	face_up
	face_fallback
	face_down
	step_end

	.align 2
MyMart:
	.2byte ITEM_FOO
	.2byte ITEM_FALLBACK
	.2byte ITEM_LAST
	.2byte ITEM_NONE

MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1_Text_0:
	.string "This script is inlined.$"

MyText::
	.string "English$"

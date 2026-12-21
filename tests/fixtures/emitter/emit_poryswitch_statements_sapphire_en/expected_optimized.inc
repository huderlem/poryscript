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
	setvar VAR_TEMP_0, 5
	msgbox MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1_Text_1
	release
	return


MyScript::
	lock
	goto_if_set FLAG_TEST, MyScript_2
MyScript_1:
	applymovement 0, MyScript_Movement_1
	msgbox MyScript_Text_1
	release
	return

MyScript_2:
	msgbox MyScript_Text_0
	applymovement 0, MyScript_Movement_0
	goto MyScript_1


MyMovement:
	face_up
	face_sapphire
	face_sapphire
	face_down
	step_end

	.align 2
MyMart:
	.2byte ITEM_FOO
	.2byte ITEM_SAPPHIRE
	.2byte ITEM_BAR
	.2byte ITEM_NONE

MyScript_Movement_0:
	walk_left
	face_up
	step_end

MyScript_Movement_1:
	walk_down
	walk_down
	face_left
	step_end

MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1_Text_0:
	.string "This script is inlined.$"

MapScripts_MAP_SCRIPT_ON_FRAME_TABLE_1_Text_1:
	.string "sapphire$"

MyScript_Text_0:
	.ascii "This is Sapphire\0"

MyScript_Text_1:
	.string "Another sapphire message$"

MyText::
	.string "English$"

# 1 ".\\edges.pory"

# 2 ".\\edges.pory"
RawFirst:
# 3 ".\\edges.pory"
	.byte 1

# 6 ".\\edges.pory"
MovementSecond:
# 7 ".\\edges.pory"
	walk_up
	step_end

	.align 2
# 10 ".\\edges.pory"
MartThird:
# 11 ".\\edges.pory"
	.2byte ITEM_POTION
	.2byte ITEM_NONE

LocalMapScripts:
# 15 ".\\edges.pory"
	map_script MAP_SCRIPT_ON_LOAD, LocalMapScripts_MAP_SCRIPT_ON_LOAD
# 18 ".\\edges.pory"
	map_script MAP_SCRIPT_ON_RESUME, ResumeScript
	.byte 0

LocalMapScripts_MAP_SCRIPT_ON_LOAD:
# 16 ".\\edges.pory"
	lock
	return


WhileIsLast::
# 22 ".\\edges.pory"
	lock
WhileIsLast_1:
	goto WhileIsLast_3

WhileIsLast_2:
# 24 ".\\edges.pory"
	one
	goto WhileIsLast_6

WhileIsLast_3:
# 23 ".\\edges.pory"
	goto_if_set FLAG_A, WhileIsLast_2
	return

WhileIsLast_4:
# 29 ".\\edges.pory"
	three
	goto WhileIsLast_1

WhileIsLast_5:
# 26 ".\\edges.pory"
	two
	return

WhileIsLast_6:
# 25 ".\\edges.pory"
	compare VAR_B, 2
	goto_if_eq WhileIsLast_5
	goto WhileIsLast_4


BreakToNextChunk::
	goto BreakToNextChunk_3

BreakToNextChunk_1:
	goto BreakToNextChunk_5

BreakToNextChunk_2:
# 35 ".\\edges.pory"
	zero
	goto BreakToNextChunk_1

BreakToNextChunk_3:
# 34 ".\\edges.pory"
	goto_if_set FLAG_A, BreakToNextChunk_2
	goto BreakToNextChunk_1

BreakToNextChunk_4:
# 41 ".\\edges.pory"
	two
	return

BreakToNextChunk_5:
# 38 ".\\edges.pory"
	one
	goto BreakToNextChunk_4


IfIsLast::
# 45 ".\\edges.pory"
	one
	goto IfIsLast_2

IfIsLast_1:
# 47 ".\\edges.pory"
	two
	return

IfIsLast_2:
# 46 ".\\edges.pory"
	goto_if_set FLAG_A, IfIsLast_1
	return


ManyElifs::
	goto ManyElifs_11

ManyElifs_1:
# 63 ".\\edges.pory"
	five
	return

ManyElifs_2:
# 53 ".\\edges.pory"
	zero
	goto ManyElifs_1

ManyElifs_3:
# 55 ".\\edges.pory"
	one
	goto ManyElifs_1

ManyElifs_4:
# 57 ".\\edges.pory"
	two
	goto ManyElifs_1

ManyElifs_5:
# 59 ".\\edges.pory"
	three
	goto ManyElifs_1

ManyElifs_6:
# 61 ".\\edges.pory"
	four
	goto ManyElifs_1

ManyElifs_7:
# 60 ".\\edges.pory"
	checktrainerflag TRAINER_A
	goto_if 1, ManyElifs_6
	goto ManyElifs_1

ManyElifs_8:
# 58 ".\\edges.pory"
	compare VAR_A, 3
	goto_if_eq ManyElifs_5
	goto ManyElifs_7

ManyElifs_9:
# 56 ".\\edges.pory"
	compare VAR_A, 2
	goto_if_eq ManyElifs_4
	goto ManyElifs_8

ManyElifs_10:
# 54 ".\\edges.pory"
	compare VAR_A, 1
	goto_if_eq ManyElifs_3
	goto ManyElifs_9

ManyElifs_11:
# 52 ".\\edges.pory"
	compare VAR_A, 0
	goto_if_eq ManyElifs_2
	goto ManyElifs_10


ManyElifsWithElse::
	goto ManyElifsWithElse_9

ManyElifsWithElse_1:
# 68 ".\\edges.pory"
	zero
	return

ManyElifsWithElse_2:
# 70 ".\\edges.pory"
	one
	return

ManyElifsWithElse_3:
# 72 ".\\edges.pory"
	two
	return

ManyElifsWithElse_4:
# 74 ".\\edges.pory"
	three
	return

ManyElifsWithElse_5:
# 76 ".\\edges.pory"
	four
	return

ManyElifsWithElse_6:
# 73 ".\\edges.pory"
	compare VAR_A, 3
	goto_if_eq ManyElifsWithElse_4
	goto ManyElifsWithElse_5

ManyElifsWithElse_7:
# 71 ".\\edges.pory"
	compare VAR_A, 2
	goto_if_eq ManyElifsWithElse_3
	goto ManyElifsWithElse_6

ManyElifsWithElse_8:
# 69 ".\\edges.pory"
	compare VAR_A, 1
	goto_if_eq ManyElifsWithElse_2
	goto ManyElifsWithElse_7

ManyElifsWithElse_9:
# 67 ".\\edges.pory"
	compare VAR_A, 0
	goto_if_eq ManyElifsWithElse_1
	goto ManyElifsWithElse_8


SwitchWithoutDefaultIsLast::
# 81 ".\\edges.pory"
	switch VAR_A
# 82 ".\\edges.pory"
	case 1, SwitchWithoutDefaultIsLast_2
# 83 ".\\edges.pory"
	case 2, SwitchWithoutDefaultIsLast_3
# 84 ".\\edges.pory"
	case 3, SwitchWithoutDefaultIsLast_3
	return

SwitchWithoutDefaultIsLast_2:
# 82 ".\\edges.pory"
	one
	return

SwitchWithoutDefaultIsLast_3:
# 84 ".\\edges.pory"
	two
	return


SwitchWithoutDefault::
	goto SwitchWithoutDefault_2

SwitchWithoutDefault_1:
# 96 ".\\edges.pory"
	three
	return

SwitchWithoutDefault_2:
# 89 ".\\edges.pory"
	switch VAR_A
# 90 ".\\edges.pory"
	case 1, SwitchWithoutDefault_3
# 93 ".\\edges.pory"
	case 2, SwitchWithoutDefault_4
	goto SwitchWithoutDefault_1

SwitchWithoutDefault_3:
# 91 ".\\edges.pory"
	one
	goto SwitchWithoutDefault_1

SwitchWithoutDefault_4:
# 94 ".\\edges.pory"
	two
	goto SwitchWithoutDefault_1


SwitchCasesTerminate::
	goto SwitchCasesTerminate_2

SwitchCasesTerminate_1:
# 104 ".\\edges.pory"
	one
	return

SwitchCasesTerminate_2:
# 100 ".\\edges.pory"
	switch VAR_A
# 101 ".\\edges.pory"
	case 1, SwitchCasesTerminate_3
# 102 ".\\edges.pory"
	case 2, SwitchCasesTerminate_4
	goto SwitchCasesTerminate_1

SwitchCasesTerminate_3:
	return

SwitchCasesTerminate_4:
	end


Labels::
# 108 ".\\edges.pory"
	one
# 109 ".\\edges.pory"
LocalLabel:
# 110 ".\\edges.pory"
	two
# 111 ".\\edges.pory"
GlobalLabel::
	goto Labels_2

Labels_1:
# 113 ".\\edges.pory"
InnerLabel:
# 114 ".\\edges.pory"
	three
	return

Labels_2:
# 112 ".\\edges.pory"
	goto_if_set FLAG_A, Labels_1
	return


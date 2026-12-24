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
# 23 ".\\edges.pory"
	goto_if_set FLAG_A, WhileIsLast_2
	return

WhileIsLast_2:
# 24 ".\\edges.pory"
	one
# 25 ".\\edges.pory"
	compare VAR_B, 2
	goto_if_eq WhileIsLast_5
# 29 ".\\edges.pory"
	three
	goto WhileIsLast_1

WhileIsLast_5:
# 26 ".\\edges.pory"
	two
	return


BreakToNextChunk::
# 34 ".\\edges.pory"
	goto_if_set FLAG_A, BreakToNextChunk_2
BreakToNextChunk_1:
# 38 ".\\edges.pory"
	one
# 41 ".\\edges.pory"
	two
	return

BreakToNextChunk_2:
# 35 ".\\edges.pory"
	zero
	goto BreakToNextChunk_1


IfIsLast::
# 45 ".\\edges.pory"
	one
# 46 ".\\edges.pory"
	goto_if_set FLAG_A, IfIsLast_1
	return

IfIsLast_1:
# 47 ".\\edges.pory"
	two
	return


ManyElifs::
# 52 ".\\edges.pory"
	compare VAR_A, 0
	goto_if_eq ManyElifs_2
# 54 ".\\edges.pory"
	compare VAR_A, 1
	goto_if_eq ManyElifs_3
# 56 ".\\edges.pory"
	compare VAR_A, 2
	goto_if_eq ManyElifs_4
# 58 ".\\edges.pory"
	compare VAR_A, 3
	goto_if_eq ManyElifs_5
# 60 ".\\edges.pory"
	checktrainerflag TRAINER_A
	goto_if 1, ManyElifs_6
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


ManyElifsWithElse::
# 67 ".\\edges.pory"
	compare VAR_A, 0
	goto_if_eq ManyElifsWithElse_1
# 69 ".\\edges.pory"
	compare VAR_A, 1
	goto_if_eq ManyElifsWithElse_2
# 71 ".\\edges.pory"
	compare VAR_A, 2
	goto_if_eq ManyElifsWithElse_3
# 73 ".\\edges.pory"
	compare VAR_A, 3
	goto_if_eq ManyElifsWithElse_4
# 76 ".\\edges.pory"
	four
	return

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
# 89 ".\\edges.pory"
	switch VAR_A
# 90 ".\\edges.pory"
	case 1, SwitchWithoutDefault_3
# 93 ".\\edges.pory"
	case 2, SwitchWithoutDefault_4
SwitchWithoutDefault_1:
# 96 ".\\edges.pory"
	three
	return

SwitchWithoutDefault_3:
# 91 ".\\edges.pory"
	one
	goto SwitchWithoutDefault_1

SwitchWithoutDefault_4:
# 94 ".\\edges.pory"
	two
	goto SwitchWithoutDefault_1


SwitchCasesTerminate::
# 100 ".\\edges.pory"
	switch VAR_A
# 101 ".\\edges.pory"
	case 1, SwitchCasesTerminate_3
# 102 ".\\edges.pory"
	case 2, SwitchCasesTerminate_4
# 104 ".\\edges.pory"
	one
	return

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
# 112 ".\\edges.pory"
	goto_if_set FLAG_A, Labels_1
	return

Labels_1:
# 113 ".\\edges.pory"
InnerLabel:
# 114 ".\\edges.pory"
	three
	return


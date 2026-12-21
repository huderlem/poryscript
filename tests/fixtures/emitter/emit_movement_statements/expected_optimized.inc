ScriptWithMovement::
	lock
	msgbox ScriptWithMovement_Text_0
	applymovement 2, MovementWalk
	waitmovement 0
	applymovement 2, MovementWalk2
	waitmovement 0
	applymovement 2, ScriptWithMovement_Movement_0
	waitmovement 0
	applymovement 2, MovementWalk3
	waitmovement 0
	release
	return


MovementWalk:
	walk_left
	walk_left
	walk_up
	walk_up
	walk_up
	walk_down
	run_down
	face_left
	step_end

MovementWalk2:
	run_left
	run_right
	run_right
	step_end

MovementWalk3::
	run_left
	run_left
	step_end

ScriptWithMovement_Movement_0:
	run_down
	run_down
	face_left
	step_end

ScriptWithMovement_Text_0:
	.string "Let's go for a walk.$"

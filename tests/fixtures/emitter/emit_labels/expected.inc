ScriptWithLabels::
	lock
	message ScriptWithLabels_Text_0
	waitmessage
MyLabel:
	goto ScriptWithLabels_3

ScriptWithLabels_1:
MyLabel4:
	pokemart EarlyTerminatedMartItems
	msgbox ScriptWithLabels_Text_1
	release
MyLabel5:
	return

ScriptWithLabels_2:
	goto ScriptWithLabels_4

ScriptWithLabels_3:
MyLabel2:
	dothing
MyLabel7:
	goto ScriptWithLabels_7

ScriptWithLabels_4:
	goto_if_set FLAG_TEMP, ScriptWithLabels_3
	goto ScriptWithLabels_1

ScriptWithLabels_5:
MyLabel3::
	goto ScriptWithLabels_2

ScriptWithLabels_6:
MyLabel6:
	foo
MyLabel8:
	goto ScriptWithLabels_5

ScriptWithLabels_7:
	compare VAR_TEST, 5
	goto_if_eq ScriptWithLabels_6
	goto ScriptWithLabels_5


ScriptWithLabels_Text_0:
	.string "We don't sell much here.$"

ScriptWithLabels_Text_1:
	.string "Come again soon.$"

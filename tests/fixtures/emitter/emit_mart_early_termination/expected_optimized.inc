ScriptWithPokemart::
	lock
	message ScriptWithPokemart_Text_0
	waitmessage
	pokemart EarlyTerminatedMartItems
	msgbox ScriptWithPokemart_Text_1
	release
	return


	.align 2
EarlyTerminatedMartItems:
	.2byte ITEM_LAVA_COOKIE
	.2byte ITEM_MOOMOO_MILK
	.2byte ITEM_NONE

ScriptWithPokemart_Text_0:
	.string "We don't sell much here.$"

ScriptWithPokemart_Text_1:
	.string "Come again soon.$"

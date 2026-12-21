TextFormatLineBreaks::
	msgbox TextFormatLineBreaks_Text_0
	trainerbattle TRAINER_BATTLE_SINGLE_NO_INTRO_TEXT, TRAINER_YOUNGSTER_TRAINERSCHOOL_OUTDOOR_SCRIPTFIGHT, 0, TextFormatLineBreaks_Text_1
	return


MyScript::
	msgbox MyScript_Text_0
	return


TextFormatLineBreaks_Text_0:
	.string "Ryder: {COLOR BLUE}You were late to getting your\n"
	.string "first Pokémon from {COLOR GREEN}Professor Cypress{COLOR BLUE}!$"

TextFormatLineBreaks_Text_1:
	.string "Not another defeat!$"

MyScript_Text_0:
	.string "Hello$"

MyText::
	.string "Hi, I'm first$"

MyText2:
	.custom "Bye!"

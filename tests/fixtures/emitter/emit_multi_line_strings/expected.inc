TestMultiLineString::
	msgbox TestMultiLineString_Text_0
	return


TestMultiLineStringWithType::
	msgbox TestMultiLineStringWithType_Text_0
	return


TestMultiLineString_Text_0:
	.string "Hello, this is line one,\n"
	.string "and this is line two,\l"
	.string "and this is line three.\p"
	.string "New paragraph here\n"
	.string "with another line.$"

TestMultiLineStringWithType_Text_0:
	.ascii "Custom type\n"
	.ascii "second line\0"

MultiLineText::
	.string "First line\n"
	.string "second line\p"
	.string "new paragraph$"

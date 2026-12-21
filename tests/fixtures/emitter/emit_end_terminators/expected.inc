ScripText::
	lock
	goto ScripText_3

ScripText_1:
	release
	end

ScripText_2:
	end

ScripText_3:
	compare VAR_FOO, 0
	goto_if_ne ScripText_2
	goto ScripText_1


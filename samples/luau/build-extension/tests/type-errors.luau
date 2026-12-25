--!strict
-- <copyright file="type-errors.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Mistakes the type checker must reject. This file is never run, each marked line is expected to
-- fail `luau-analyze`.

local Sml = require("../soup/sml")
local Soup = require("../soup/soup")

local InvalidTask: Soup.SoupTask = {
	name = "InvalidTask",
	runBefore = "BuildTask", -- Expect error: must be a list
	runAfter = {},

	evaluate = function(soup: Soup.Soup)
		soup.inof("Hello") -- Expect error: misspelled function

		local build = Sml.ensureTable(soup.activeState, "Build")
		local definitions = Sml.ensureStringList(build, "PreprocessorDefinitions")
		table.insert(definitions, 42) -- Expect error: must be a string

		local directory: string = build["TargetDirectory"] -- Expect error: unchecked SML value

		soup.createOperation({ title = "Missing Fields", executable = directory }) -- Expect error
	end,
}

return InvalidTask

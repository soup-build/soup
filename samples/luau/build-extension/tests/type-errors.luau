--!strict
-- <copyright file="type-errors.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Mistakes the type checker must reject. This file is never run, each marked line is expected to
-- fail `luau-analyze`.

local BuildState = require("../extension/build-state")
local Soup = require("../../soup/soup")

return Soup.task({
	name = "InvalidTask",
	runBefore = {},
	runAfter = {},

	globalState = BuildState.GlobalState,
	activeState = BuildState.ActiveState,
	sharedState = BuildState.SharedState,

	evaluate = function(soup: BuildState.Context)
		local build = soup.activeState.Build
		print(build.Sorce) -- Expect error: misspelled property
		print(build.Source[1].Fiel) -- Expect error: misspelled property of a list item
		table.insert(build.Source, { File = 42 }) -- Expect error: must be a string
		table.insert(build.PreprocessorDefinitions, "A") -- Expect error: might be missing
		build.TargetType = "Exe" -- Expect error: not a known value
		soup.sharedState.CustomBuild = { Definitions = {} } -- Expect error: missing Version
		soup.createOperation({ title = "Missing Fields" }) -- Expect error: missing fields
	end,
})

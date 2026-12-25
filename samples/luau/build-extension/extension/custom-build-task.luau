--!strict
-- <copyright file="custom-build-task.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The Luau version of samples/cpp/build-extension/extension/custom-build-task.wren

local Sml = require("../soup/sml")
local Soup = require("../soup/soup")

local CustomBuildTask: Soup.SoupTask = {
	name = "CustomBuildTask",
	runBefore = { "BuildTask" },
	runAfter = {},

	evaluate = function(soup: Soup.Soup)
		soup.info("Running Before Build!")

		-- As a sample of what a build extension can do we set a new
		-- preprocessor definition to influence the build
		local build = Sml.ensureTable(soup.activeState, "Build")
		local definitions = Sml.ensureStringList(build, "PreprocessorDefinitions")
		table.insert(definitions, "SPECIAL_BUILD")

		-- Run a custom tool as part of the build
		local context = Sml.getTable(soup.globalState, "Context")
		soup.createOperation({
			title = "Run Custom Tool",
			executable = Soup.resolveToolExecutable(soup, "samples-cpp-build-extension-tool"),
			arguments = {},
			workingDirectory = Sml.getString(context, "PackageDirectory"),
			declaredInput = {},
			declaredOutput = {},
		})
	end,
}

return CustomBuildTask

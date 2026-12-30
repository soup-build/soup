--!strict
-- <copyright file="custom-build-task.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The Luau version of samples/cpp/build-extension/extension/custom-build-task.wren

local BuildState = require("./build-state")
local Soup = require("../../soup/soup")

local ToolName = "samples-cpp-build-extension-tool"

return Soup.task({
	name = "CustomBuildTask",
	runBefore = { "BuildTask" },
	runAfter = {},

	globalState = BuildState.GlobalState,
	activeState = BuildState.ActiveState,
	sharedState = BuildState.SharedState,

	evaluate = function(soup: BuildState.Context)
		soup.info("Running Before Build!")

		-- As a sample of what a build extension can do we set a new
		-- preprocessor definition to influence the build
		local build = soup.activeState.Build
		local definitions = build.PreprocessorDefinitions or {}
		table.insert(definitions, "SPECIAL_BUILD")
		build.PreprocessorDefinitions = definitions

		-- Tell the packages that depend on this one what was set
		soup.sharedState.CustomBuild = {
			Version = { major = 1, minor = 0, patch = 0 },
			Definitions = { "SPECIAL_BUILD" },
		}

		-- Run a custom tool as part of the build
		local tool = soup.globalState.Dependencies.Tool[ToolName]
		if tool == nil then
			error(`Missing Tool Dependency "{ToolName}"`)
		end
		soup.createOperation({
			title = "Run Custom Tool",
			executable = tool.SharedState.Build.RunExecutable,
			arguments = {},
			workingDirectory = soup.globalState.Context.PackageDirectory,
			declaredInput = {},
			declaredOutput = {},
		})
	end,
})

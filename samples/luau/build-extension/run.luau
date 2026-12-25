--!strict
-- <copyright file="run.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- A stand-in for the Soup generate phase. It runs the task against sample state and prints the
-- resulting state and operations as SML.

local CustomBuildTask = require("./extension/custom-build-task")
local Sml = require("../soup/sml")
local Soup = require("../soup/soup")

local operations: Sml.List = Sml.rawList({})
local Strings = Sml.list(Sml.string)

local host: Soup.Host = {
	globalState = {
		Context = { PackageDirectory = "/sample/application/", HostPlatform = "Linux" },
		Dependencies = {
			Tool = {
				["samples-cpp-build-extension-tool"] = {
					SharedState = { Build = { RunExecutable = "/sample/tool/bin/tool" } },
				},
			},
		},
	},
	activeState = {
		-- The task does not declare `Architecture` or `Clang`, they have to be preserved
		Build = {
			TargetType = "Executable",
			Architecture = "x64",
			Source = { { File = "main.cpp" }, { File = "helper.cpp", Module = "Helper" } },
		},
		Clang = { Version = 23, Flags = Sml.rawList({}) },
	},
	sharedState = Sml.rawTable({}),
	createOperation = function(operation)
		table.insert(
			operations,
			Sml.rawTable({
				Title = operation.title,
				Executable = operation.executable,
				Arguments = Strings.encode(operation.arguments, "Arguments"),
				WorkingDirectory = operation.workingDirectory,
				DeclaredInput = Strings.encode(operation.declaredInput, "DeclaredInput"),
				DeclaredOutput = Strings.encode(operation.declaredOutput, "DeclaredOutput"),
			})
		)
	end,
	createPreprocessorOperation = function(_operation)
		error("The sample does not use preprocessor operations")
	end,
	info = function(message)
		print(`# {message}`)
	end,
}

CustomBuildTask.evaluate(host)

print(Sml.toString(host.activeState, "ActiveState"))
print(Sml.toString(host.sharedState, "SharedState"))
print(Sml.toString(operations, "Operations"))

--!strict
-- <copyright file="run.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- A stand-in for the Soup generate phase. It runs the task against sample state and prints the
-- resulting active state and operations as SML.

local CustomBuildTask = require("./extension/custom-build-task")
local Sml = require("./soup/sml")
local Soup = require("./soup/soup")

local activeState = Sml.table({
	Build = Sml.table({
		PreprocessorDefinitions = Sml.list({ "EXISTING" }),
		Source = Sml.list({ "main.cpp" }),
	}),
})
local operations = Sml.list({})

local soup: Soup.Soup = {
	globalState = Sml.table({
		Context = Sml.table({ PackageDirectory = "/sample/application/" }),
		Dependencies = Sml.table({
			Tool = Sml.table({
				["samples-cpp-build-extension-tool"] = Sml.table({
					SharedState = Sml.table({
						Build = Sml.table({ RunExecutable = "/sample/tool/bin/tool" }),
					}),
				}),
			}),
		}),
	}),
	activeState = activeState,
	sharedState = Sml.table({}),
	createOperation = function(operation)
		table.insert(
			operations,
			Sml.table({
				Title = operation.title,
				Executable = operation.executable,
				Arguments = Sml.list(table.clone(operation.arguments) :: Sml.List),
				WorkingDirectory = operation.workingDirectory,
				DeclaredInput = Sml.list(table.clone(operation.declaredInput) :: Sml.List),
				DeclaredOutput = Sml.list(table.clone(operation.declaredOutput) :: Sml.List),
			})
		)
	end,
	info = function(message)
		print(`# {message}`)
	end,
}

CustomBuildTask.evaluate(soup)

print(Sml.toString(activeState, "ActiveState"))
print(Sml.toString(operations, "Operations"))

--!strict
-- <copyright file="soup.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The typed interface between Soup and a build extension.
-- It mirrors the `Soup` and `SoupTask` classes that Soup exposes to Wren.

local Sml = require("./sml")

export type Operation = {
	title: string,
	executable: string,
	arguments: { string },
	workingDirectory: string,
	declaredInput: { string },
	declaredOutput: { string },
}

export type Soup = {
	read globalState: Sml.Table,
	read activeState: Sml.Table,
	read sharedState: Sml.Table,
	read createOperation: (operation: Operation) -> (),
	read info: (message: string) -> (),
}

export type SoupTask = {
	name: string,
	runBefore: { string },
	runAfter: { string },
	evaluate: (soup: Soup) -> (),
}

local Module = {}

-- Find the executable of a tool that the extension depends on
function Module.resolveToolExecutable(soup: Soup, dependencyName: string): string
	local dependencies = Sml.getTable(soup.globalState, "Dependencies")
	local tools = Sml.getTable(dependencies, "Tool")
	local dependency = Sml.getTable(tools, dependencyName)
	local sharedState = Sml.getTable(dependency, "SharedState")
	return Sml.getString(Sml.getTable(sharedState, "Build"), "RunExecutable")
end

return table.freeze(Module)

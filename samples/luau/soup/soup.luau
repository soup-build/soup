--!strict
-- <copyright file="soup.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The typed interface between Soup and a build extension

local Sml = require("./sml")

export type Operation = {
	title: string,
	executable: string,
	arguments: { string },
	workingDirectory: string,
	declaredInput: { string },
	declaredOutput: { string },
}

-- An operation that reads files to discover how to build them. The result is available to the
-- second pass.
export type PreprocessorOperation = {
	title: string,
	executable: string,
	arguments: { string },
	workingDirectory: string,
	declaredInput: { string },
}

-- What the generate phase provides. The state is untyped SML.
export type Host = {
	read globalState: Sml.Value,
	activeState: Sml.Value,
	sharedState: Sml.Value,
	read createOperation: (operation: Operation) -> (),
	read createPreprocessorOperation: (operation: PreprocessorOperation) -> (),
	read info: (message: string) -> (),
}

-- What the generate phase runs
export type SoupTask = {
	read name: string,
	read runBefore: { string },
	read runAfter: { string },
	read evaluate: (host: Host) -> (),
}

-- What a build extension receives. The types come from the schemas of the task.
export type Context<Global, Active, Shared> = {
	read globalState: Global,
	read activeState: Active,
	read sharedState: Shared,
	read createOperation: (operation: Operation) -> (),
	read createPreprocessorOperation: (operation: PreprocessorOperation) -> (),
	read info: (message: string) -> (),
}

export type TaskDefinition<Global, Active, Shared> = {
	name: string,
	runBefore: { string },
	runAfter: { string },
	globalState: Sml.Schema<Global>,
	activeState: Sml.Schema<Active>,
	sharedState: Sml.Schema<Shared>,
	evaluate: (soup: Context<Global, Active, Shared>) -> (),
}

local Soup = {}

-- Create a task that decodes the state before it runs and encodes the changes afterwards.
-- The state is only updated when all of it is valid.
function Soup.task<Global, Active, Shared>(
	definition: TaskDefinition<Global, Active, Shared>
): SoupTask
	return {
		name = definition.name,
		runBefore = definition.runBefore,
		runAfter = definition.runAfter,
		evaluate = function(host: Host)
			local activeState = definition.activeState.decode(host.activeState, "ActiveState")
			local sharedState = definition.sharedState.decode(host.sharedState, "SharedState")

			definition.evaluate({
				globalState = definition.globalState.decode(host.globalState, "GlobalState"),
				activeState = activeState,
				sharedState = sharedState,
				createOperation = host.createOperation,
				createPreprocessorOperation = host.createPreprocessorOperation,
				info = host.info,
			})

			local newActiveState = definition.activeState.encode(activeState, "ActiveState")
			local newSharedState = definition.sharedState.encode(sharedState, "SharedState")
			host.activeState = newActiveState
			host.sharedState = newSharedState
		end,
	}
end

return table.freeze(Soup)

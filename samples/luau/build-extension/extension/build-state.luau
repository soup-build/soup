--!strict
-- <copyright file="build-state.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The parts of the build state that the custom build task uses. Small schemas are combined into
-- larger ones, and the static types are derived from them.

local Sml = require("../../soup/sml")
local Soup = require("../../soup/soup")

local SourceFile = Sml.object({
	File = Sml.string,
	Module = Sml.optional(Sml.string),
	IsInterface = Sml.optional(Sml.boolean),
})

local Build = Sml.openObject({
	TargetType = Sml.enum({ Executable = true, StaticLibrary = true, DynamicLibrary = true }),
	Source = Sml.list(SourceFile),
	PreprocessorDefinitions = Sml.optional(Sml.list(Sml.string)),
})

-- The shared state of a tool that was built as a dependency
local Tool = Sml.openObject({
	SharedState = Sml.openObject({
		Build = Sml.openObject({ RunExecutable = Sml.string }),
	}),
})

local CustomBuild = Sml.object({
	Version = Sml.version,
	Definitions = Sml.list(Sml.string),
})

local GlobalState = Sml.openObject({
	Context = Sml.openObject({ PackageDirectory = Sml.string }),
	Dependencies = Sml.openObject({ Tool = Sml.map(Tool) }),
})
local ActiveState = Sml.openObject({ Build = Build })
local SharedState = Sml.openObject({ CustomBuild = Sml.optional(CustomBuild) })

-- The typed state that the task receives
export type Context = Soup.Context<
	Sml.TypeOf<typeof(GlobalState)>,
	Sml.TypeOf<typeof(ActiveState)>,
	Sml.TypeOf<typeof(SharedState)>
>

return table.freeze({
	GlobalState = GlobalState,
	ActiveState = ActiveState,
	SharedState = SharedState,
})

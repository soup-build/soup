--!strict
-- <copyright file="sml-tests.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Checks the SML rules that the type checker cannot enforce

local Path = require("../path")
local Sml = require("../sml")

local function expectEqual(actual: string, expected: string)
	if actual ~= expected then
		error(`Expected:\n{expected}\nActual:\n{actual}`, 2)
	end
end

local function expectError(expected: string, callback: () -> ())
	local success, message = pcall(callback :: () -> ...unknown)
	if success then
		error(`Expected an error: {expected}`, 2)
	end
	expectEqual(tostring(message), expected)
end

local Item = Sml.object({ File = Sml.string, IsInterface = Sml.optional(Sml.boolean) })
local Recipe = Sml.object({
	Name = Sml.string,
	Version = Sml.version,
	Type = Sml.enum({ Executable = true, StaticLibrary = true }),
	Level = Sml.optional(Sml.integer),
	Source = Sml.list(Item),
	Macros = Sml.map(Sml.string),
})

local function createRecipe(): Sml.Table
	return {
		Name = "a",
		Version = "1.2.3",
		Type = "Executable",
		Level = 2,
		Source = { { File = "a.cpp", IsInterface = true }, { File = "b.cpp" } },
		Macros = { ["c|d"] = "x" },
	}
end

-- A value is unchanged after a round trip
local recipe = Recipe.decode(createRecipe(), "Recipe")
expectEqual(
	Sml.toString(Recipe.encode(recipe, "Recipe"), "Recipe"),
	Sml.toString(createRecipe(), "Recipe")
)

-- Runtime types are encoded back to their SML form
recipe.Version.major += 1
expectEqual(Sml.toString((Recipe.encode(recipe, "Recipe") :: Sml.Table).Version, "V"), "V: '2.2.3'")

-- The schema keeps empty lists and tables distinct
recipe.Source = {}
recipe.Macros = {}
local empty = Recipe.encode(recipe, "Recipe") :: Sml.Table
expectEqual(Sml.toString(empty.Source, "Root"), "Root: []")
expectEqual(Sml.toString(empty.Macros, "Root"), "Root: {}")
expectError("SML property [Root.A] cannot be ambiguous {}", function()
	Sml.toString({ A = {} }, "Root")
end)

-- Invalid properties are reported with their full path
local function expectDecodeError(expected: string, name: string, value: Sml.Value?)
	expectError(expected, function()
		local invalid: { [string]: Sml.Value? } = createRecipe() :: any
		invalid[name] = value
		Recipe.decode(invalid, "Recipe")
	end)
end
expectDecodeError("SML property [Recipe.Name] is required", "Name", nil)
expectDecodeError("SML property [Recipe.Name] must be a string, found number", "Name", 1)
expectDecodeError("SML property [Recipe.Sorce] is not declared", "Sorce", "a")
expectDecodeError("SML property [Recipe.Type] has unknown value 'Exe'", "Type", "Exe")
expectDecodeError("SML property [Recipe.Level] must be an integer, found 1.5", "Level", 1.5)
expectDecodeError("SML property [Recipe.Version] must be a version, found '1.x'", "Version", "1.x")
expectDecodeError("SML property [Recipe.Source] must be a list, found table", "Source", { a = 1 })
expectDecodeError("SML property [Recipe.Source[1].File] is required", "Source", {
	{ IsInterface = true } :: Sml.Table,
} :: Sml.List)

-- An open object keeps the properties it does not declare, also inside of a list
local View = Sml.list(Sml.openObject({ A = Sml.optional(Sml.string) }))
local view = View.decode({ { A = "x", B = Sml.rawList({}) } :: Sml.Table }, "Root")
view[1].A = nil
expectEqual(Sml.toString(View.encode(view, "Root"), "Root"), "Root: [\n\t{\n\t\t'B': []\n\t}\n]")

-- Paths are normalized
local normalizedPaths: { [string]: string } = {
	["a.cpp"] = "./a.cpp",
	["bin/"] = "./bin/",
	[""] = "./",
	["C:"] = "C:/",
	["C:\\a\\..\\b"] = "C:/b",
	["/a//./b/"] = "/a/b/",
	["../a/../../b"] = "../../b",
	["./.."] = "./..",
}
for value, expected in normalizedPaths do
	expectEqual(Path.parse(value).text, expected)
end

-- Text that SML cannot represent is rejected
expectError("SML property [Root] cannot contain a quote or newline", function()
	Sml.toString("it's", "Root")
end)

print("All SML tests passed")

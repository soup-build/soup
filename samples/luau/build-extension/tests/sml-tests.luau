--!strict
-- <copyright file="sml-tests.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Checks the SML rules that the type checker cannot enforce

local Sml = require("../soup/sml")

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

-- Empty lists and tables stay distinct
expectEqual(Sml.toString(Sml.list({}), "Root"), "Root: []")
expectEqual(Sml.toString(Sml.table({}), "Root"), "Root: {}")
expectError("SML property [Root.A] cannot be ambiguous {}", function()
	Sml.toString({ A = {} }, "Root")
end)

-- Every value type is written with sorted keys
expectEqual(
	Sml.toString({ b = true, a = 1, ["c|d"] = { "x" } }, "Root"),
	"Root: {\n\t'a': 1\n\t'b': true\n\t'c|d': [\n\t\t'x'\n\t]\n}"
)

-- Text that SML cannot represent is rejected
expectError("SML property [Root] cannot contain a quote or newline", function()
	Sml.toString("it's", "Root")
end)

-- Missing and mistyped properties are reported when they are read
expectError("SML property [Name] must be a string, found nil", function()
	Sml.getString({}, "Name")
end)
expectError("SML property [Name] must be a string, found number", function()
	Sml.getString({ Name = 1 }, "Name")
end)
expectError("SML property [Flags[2]] must be a string, found number", function()
	Sml.ensureStringList({ Flags = { "a", 2 } }, "Flags")
end)

-- Ensured properties are added to the parent
local parent = Sml.table({})
table.insert(Sml.ensureStringList(Sml.ensureTable(parent, "Build"), "Flags"), "a")
expectEqual(
	Sml.toString(parent, "Root"),
	"Root: {\n\t'Build': {\n\t\t'Flags': [\n\t\t\t'a'\n\t\t]\n\t}\n}"
)

print("All SML tests passed")

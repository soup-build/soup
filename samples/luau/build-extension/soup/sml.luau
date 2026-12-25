--!strict
-- <copyright file="sml.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Typed access to SML values.
--
-- Build state arrives as untyped SML, so its shape has to be checked when the extension runs.
-- Each function here checks a value and returns it with a precise type, which lets the type
-- checker verify everything that happens afterwards. This is the only module that uses `any`.

export type Value = string | number | boolean | List | Table
export type List = { Value }
export type Table = { [string]: Value }

local Sml = {}

-- Luau uses one table type for both SML lists and SML tables, so a plain `{}` is ambiguous.
-- Values created through this module carry a marker that keeps the two distinct when empty.
local ListMarker = table.freeze({})
local TableMarker = table.freeze({})

local function describe(value: unknown): string
	if type(value) ~= "table" then
		return type(value)
	end

	local marker = getmetatable(value :: any)
	if marker == ListMarker or #(value :: any) > 0 then
		return "list"
	elseif marker ~= TableMarker and next(value :: any) == nil then
		return "ambiguous {}"
	else
		return "table"
	end
end

local function check(value: unknown, expected: string, path: string)
	local actual = describe(value)
	if actual ~= expected then
		error(`SML property [{path}] must be a {expected}, found {actual}`, 0)
	end
end

-- Create a list that remains a list when it is empty
function Sml.list(values: List): List
	return setmetatable(values :: any, ListMarker) :: any
end

-- Create a table that remains a table when it is empty
function Sml.table(values: Table): Table
	return setmetatable(values :: any, TableMarker) :: any
end

-- Get a required string
function Sml.getString(parent: Table, key: string): string
	local value: any = parent[key]
	check(value, "string", key)
	return value
end

-- Get a required table
function Sml.getTable(parent: Table, key: string): Table
	local value: any = parent[key]
	check(value, "table", key)
	return value
end

-- Get a table, adding an empty one if it is missing
function Sml.ensureTable(parent: Table, key: string): Table
	if parent[key] == nil then
		parent[key] = Sml.table({})
	end
	return Sml.getTable(parent, key)
end

-- Get a list of strings, adding an empty one if it is missing
function Sml.ensureStringList(parent: Table, key: string): { string }
	if parent[key] == nil then
		parent[key] = Sml.list({})
	end
	local list: any = parent[key]
	check(list, "list", key)
	for index, value in list do
		check(value, "string", `{key}[{index}]`)
	end
	return list
end

local function writeString(value: string, path: string): string
	-- SML strings have no escape sequences
	if string.find(value, "['\r\n]") then
		error(`SML property [{path}] cannot contain a quote or newline`, 0)
	end
	return `'{value}'`
end

local function writeValue(value: any, indent: string, path: string): string
	local kind = describe(value)
	local childIndent = indent .. "\t"
	local lines: { string } = {}

	if kind == "string" then
		return writeString(value, path)
	elseif kind == "number" or kind == "boolean" then
		return tostring(value)
	elseif kind == "list" then
		for index, item in value do
			check(index, "number", `{path} index`)
			local text = writeValue(item, childIndent, `{path}[{index}]`)
			table.insert(lines, `{childIndent}{text}\n`)
		end
		return if #lines == 0 then "[]" else `[\n{table.concat(lines)}{indent}]`
	elseif kind == "table" then
		-- Sort the keys to keep the output reproducible, Luau does not define an order
		local keys: { string } = {}
		for key in value do
			check(key, "string", `{path} key`)
			table.insert(keys, key)
		end
		table.sort(keys)
		for _, key in keys do
			local text = writeValue(value[key], childIndent, `{path}.{key}`)
			table.insert(lines, `{childIndent}{writeString(key, path)}: {text}\n`)
		end
		return if #lines == 0 then "\{}" else `\{\n{table.concat(lines)}{indent}}`
	else
		error(`SML property [{path}] cannot be {kind}`, 0)
	end
end

-- Convert a value to SML text
function Sml.toString(value: Value, name: string): string
	return `{name}: {writeValue(value, "", name)}`
end

return table.freeze(Sml)

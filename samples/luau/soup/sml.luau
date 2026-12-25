--!strict
-- <copyright file="sml.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Schemas that convert between SML values and typed Luau values.
--
-- A schema is declared once. The type checker derives the static type from it, `decode` checks
-- an SML value and returns that type, and `encode` converts it back:
--
--     local Recipe = Sml.object({ Name = Sml.string, Source = Sml.list(Sml.string) })
--     local recipe = Recipe.decode(value, "Recipe") -- { Name: string, Source: { string } }
--
-- `any` is only used in this module, where the checks are made at runtime.

local Path = require("./path")

export type Value = string | number | boolean | List | Table
export type List = { Value }
export type Table = { [string]: Value }

export type Schema<T> = {
	read decode: (value: unknown, path: string) -> T,
	read encode: (value: T, path: string) -> Value,
}

export type Version = { major: number, minor: number?, patch: number? }

-- The type that a schema decodes to
export type function TypeOf(schema)
	return schema:readproperty(types.singleton("decode")):returns().head[1]
end

-- The type of an object from a table of property schemas
type function TypeOfShape(shape)
	local result = types.newtable()
	for name, property in shape:properties() do
		local decode = property.read:readproperty(types.singleton("decode"))
		result:setproperty(name, decode:returns().head[1])
	end
	return result
end

local Sml = {}

-- Luau uses one table type for both SML lists and SML tables, so a plain `{}` is ambiguous.
-- Encoded values carry a marker that keeps the two distinct when empty.
local ListMarker = table.freeze({})
local TableMarker = table.freeze({})

-- The undeclared properties of each decoded open object
local undeclared: { [any]: Table } = setmetatable({} :: any, { __mode = "k" }) :: any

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
	-- The schema resolves which kind of empty value was meant
	local isResolved = actual == "ambiguous {}" and (expected == "list" or expected == "table")
	if value == nil then
		error(`SML property [{path}] is required`, 0)
	elseif actual ~= expected and not isResolved then
		error(`SML property [{path}] must be a {expected}, found {actual}`, 0)
	end
end

local function primitive(name: string): any
	local function convert(value: unknown, path: string): any
		check(value, name, path)
		return value
	end
	return table.freeze({ decode = convert, encode = convert })
end

-- Mark a raw SML list
function Sml.rawList(values: List): List
	return setmetatable(values :: any, ListMarker) :: any
end

-- Mark a raw SML table
function Sml.rawTable(values: Table): Table
	return setmetatable(values :: any, TableMarker) :: any
end

Sml.string = primitive("string") :: Schema<string>
Sml.boolean = primitive("boolean") :: Schema<boolean>

local function convertInteger(value: unknown, path: string): number
	check(value, "number", path)
	local number: number = value :: any
	if number % 1 ~= 0 then
		error(`SML property [{path}] must be an integer, found {number}`, 0)
	end
	return number
end

Sml.integer = table.freeze({
	decode = convertInteger,
	encode = convertInteger :: (number, string) -> Value,
}) :: Schema<number>

-- A version is text in the build state, but the build logic works with its parts
Sml.version = table.freeze({
	decode = function(value: unknown, path: string): Version
		check(value, "string", path)
		local parts: { number } = {}
		for _, part in string.split(value :: any, ".") do
			local number = if string.match(part, "^%d+$") then tonumber(part) else nil
			if number == nil or #parts == 3 then
				error(`SML property [{path}] must be a version, found '{value}'`, 0)
			end
			table.insert(parts, number)
		end
		return { major = parts[1], minor = parts[2], patch = parts[3] }
	end,
	encode = function(value: Version, _path: string): Value
		local text = tostring(value.major)
		if value.minor ~= nil then
			text ..= `.{value.minor}`
			if value.patch ~= nil then
				text ..= `.{value.patch}`
			end
		end
		return text
	end,
}) :: Schema<Version>

-- A path is text in the build state. It is normalized when it is decoded.
Sml.path = table.freeze({
	decode = function(value: unknown, path: string): Path.Path
		check(value, "string", path)
		return Path.parse(value :: any)
	end,
	encode = function(value: Path.Path, _path: string): Value
		return value.text
	end,
}) :: Schema<Path.Path>

-- Any SML value, for data that is passed along without being used
local function convertValue(value: any, path: string): any
	if value == nil then
		error(`SML property [{path}] is required`, 0)
	end
	return value
end
Sml.value = table.freeze({ decode = convertValue, encode = convertValue }) :: Schema<Value>

-- One of a fixed set of strings, given as the keys of a table
function Sml.enum<S>(names: S): Schema<keyof<S>>
	local function convert(value: any, path: string): any
		check(value, "string", path)
		if (names :: any)[value] == nil then
			error(`SML property [{path}] has unknown value '{value}'`, 0)
		end
		return value
	end
	return table.freeze({ decode = convert, encode = convert }) :: any
end

-- A property that can be missing
function Sml.optional<S>(schema: S): Schema<TypeOf<S>?>
	local inner: any = schema
	return table.freeze({
		decode = function(value: any, path: string): any
			return if value == nil then nil else inner.decode(value, path)
		end,
		encode = function(value: any, path: string): any
			return if value == nil then nil else inner.encode(value, path)
		end,
	}) :: any
end

local function collection(kind: string, keyType: string, marker: any, item: any): any
	local function convert(value: any, path: string, convertItem: any): any
		check(value, kind, path)
		local result: any = {}
		for key, child in value do
			local childPath = if kind == "list" then `{path}[{key}]` else `{path}.{key}`
			check(key, keyType, `{childPath} key`)
			result[key] = convertItem(child, childPath)
		end
		return result
	end
	return table.freeze({
		decode = function(value: any, path: string): any
			return convert(value, path, item.decode)
		end,
		encode = function(value: any, path: string): any
			return setmetatable(convert(value, path, item.encode), marker)
		end,
	})
end

-- A list where every item has the same schema
function Sml.list<S>(item: S): Schema<{ TypeOf<S> }>
	return collection("list", "number", ListMarker, item)
end

-- A table with any keys where every value has the same schema
function Sml.map<S>(item: S): Schema<{ [string]: TypeOf<S> }>
	return collection("table", "string", TableMarker, item)
end

local function object(shape: any, isOpen: boolean): any
	return table.freeze({
		decode = function(value: any, path: string): any
			check(value, "table", path)
			local result: any = {}
			local extra: Table = {}
			for name, child in value do
				if shape[name] == nil then
					if not isOpen then
						error(`SML property [{path}.{name}] is not declared`, 0)
					end
					extra[name] = child
				end
			end
			for name, schema in shape do
				result[name] = schema.decode(value[name], `{path}.{name}`)
			end
			if isOpen then
				undeclared[result] = extra
			end
			return result
		end,
		encode = function(value: any, path: string): any
			check(value, "table", path)
			for name in value do
				if shape[name] == nil then
					error(`SML property [{path}.{name}] is not declared`, 0)
				end
			end
			local result: any = table.clone(undeclared[value] or {})
			for name, schema in shape do
				result[name] = schema.encode(value[name], `{path}.{name}`)
			end
			return Sml.rawTable(result)
		end,
	})
end

-- A table with declared properties. Any other property is an error.
function Sml.object<S>(shape: S): Schema<TypeOfShape<S>>
	return object(shape, false)
end

-- A view of a table that is shared with other extensions. Properties that are not declared are
-- hidden from the typed value and written back unchanged.
function Sml.openObject<S>(shape: S): Schema<TypeOfShape<S>>
	return object(shape, true)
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

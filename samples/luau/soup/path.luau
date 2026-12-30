--!strict
-- <copyright file="path.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- A normalized path, using the same rules as `Path` in the Wren build-utils package

export type Path = { read text: string }

local Path = {}

local function isRoot(value: string): boolean
	return value == "" or string.match(value, "^%a:$") ~= nil
end

-- Resolve the parent, relative and empty directories inside of a path
local function normalize(directories: { string }, hasRoot: boolean)
	local index = 1
	while index <= #directories do
		local current = directories[index]
		local previous = directories[index - 1]
		if current == "" or (current == "." and (hasRoot or index ~= 1)) then
			table.remove(directories, index)
		elseif current ~= ".." or previous == nil or previous == ".." then
			index += 1
		elseif previous == "." then
			table.remove(directories, index - 1)
		else
			table.remove(directories, index)
			table.remove(directories, index - 1)
			index -= 1
		end
	end
end

function Path.parse(value: string): Path
	local directories = string.split((string.gsub(value, "\\", "/")), "/")
	local fileName = table.remove(directories) or ""

	-- The first part is either a root, or relative to the current directory
	local root: string? = nil
	local first = directories[1]
	if first == nil then
		if fileName ~= "" and isRoot(fileName) then
			root = fileName
			fileName = ""
		elseif fileName ~= "." and fileName ~= ".." then
			table.insert(directories, ".")
		end
	elseif isRoot(first) then
		root = first
		table.remove(directories, 1)
	elseif first ~= "." and first ~= ".." then
		table.insert(directories, 1, ".")
	end

	normalize(directories, root ~= nil)
	if root ~= nil then
		table.insert(directories, 1, root)
	end
	table.insert(directories, fileName)
	return table.freeze({ text = table.concat(directories, "/") })
end

return table.freeze(Path)

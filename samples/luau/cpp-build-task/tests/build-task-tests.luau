--!strict
-- <copyright file="build-task-tests.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- Runs the build task with a stub engine that records its arguments

local BuildEngine = require("../build-engine")
local Path = require("../../soup/path")
local Sml = require("../../soup/sml")
local Soup = require("../../soup/soup")
local createBuildTask = require("../build-task")

type Run = {
	arguments: BuildEngine.BuildArguments?,
	compiler: string?,
	host: Soup.Host,
	logs: { string },
	operations: { Soup.Operation },
	preprocessorOperations: { Soup.PreprocessorOperation },
}

local function expectEqual(actual: unknown, expected: unknown)
	if actual ~= expected then
		error(`Expected:\n{expected}\nActual:\n{actual}`, 2)
	end
end

local operation: BuildEngine.BuildOperation = {
	title = "Compile",
	executable = Path.parse("/bin/clang"),
	arguments = { "-c" },
	workingDirectory = Path.parse("/target/"),
	declaredInput = { Path.parse("main.cpp") },
	declaredOutput = { Path.parse("obj/main.o") },
}

-- Run the task with the required build properties and the provided ones
local function run(
	properties: Sml.Table,
	globalState: Sml.Table,
	scanOperations: { BuildEngine.BuildOperation }
): Run
	local build: Sml.Table = {
		Architecture = "x64",
		System = "Linux",
		Compiler = "Clang",
		TargetName = "program",
		TargetType = "Executable",
		LanguageStandard = "CPP20",
		SourceRootDirectory = "/source/",
		TargetRootDirectory = "/target/",
		ObjectDirectory = "./obj/",
		BinaryDirectory = "./bin/",
	}
	for name, value in properties do
		build[name] = value
	end

	local activeState: Sml.Table = {
		Build = build,
		Clang = { Version = 23, Archiver = "/bin/ar", CppCompiler = "/bin/clang" } :: Sml.Table,
	}
	local logs: { string } = {}
	local operations: { Soup.Operation } = {}
	local preprocessorOperations: { Soup.PreprocessorOperation } = {}
	local host: Soup.Host = {
		globalState = globalState,
		activeState = activeState,
		sharedState = Sml.rawTable({}),
		createOperation = function(value)
			table.insert(operations, value)
		end,
		createPreprocessorOperation = function(value)
			table.insert(preprocessorOperations, value)
		end,
		info = function(message)
			table.insert(logs, message)
		end,
	}
	local result: Run = {
		host = host,
		logs = logs,
		operations = operations,
		preprocessorOperations = preprocessorOperations,
	}

	local function createCompiler(name: string): (tools: unknown) -> BuildEngine.Compiler
		return function(_tools)
			result.compiler = name
			return { name = name }
		end
	end
	local function executePass1(arguments: BuildEngine.BuildArguments): { BuildEngine.BuildOperation }
		result.arguments = arguments
		return scanOperations
	end
	local function executePass2(arguments: BuildEngine.BuildArguments): BuildEngine.BuildResult
		result.arguments = arguments
		return {
			buildOperations = { operation },
			moduleDependencies = arguments.moduleDependencies,
			linkDependencies = {},
			internalLinkDependencies = arguments.linkDependencies,
			runtimeDependencies = arguments.runtimeDependencies,
			publicIncludes = {},
			targetFile = Path.parse("/target/bin/program"),
		}
	end
	local task = createBuildTask({
		clang = createCompiler("Clang"),
		gcc = createCompiler("GCC"),
		msvc = createCompiler("MSVC"),
		engine = function(_compiler, _soup)
			return { executePass1 = executePass1, executePass2 = executePass2 }
		end,
	})
	task.evaluate(host)
	return result
end

local pass1: Sml.Table = {}
local pass2: Sml.Table = { Preprocessors = Sml.rawTable({}) }

local function getArguments(properties: Sml.Table): BuildEngine.BuildArguments
	local arguments = run(properties, pass2, {}).arguments
	assert(arguments, "The engine did not run")
	return arguments
end

-- The second pass registers the build operations and the shared state
local second = run({ LinkLibraries = { "a.lib" } }, pass2, {})
expectEqual(second.compiler, "Clang")
expectEqual(table.concat(second.logs, "|"), "Using Compiler: Clang|Build Generate Done")
expectEqual(#second.preprocessorOperations, 0)
expectEqual(second.operations[1].declaredOutput[1], "./obj/main.o")
expectEqual(
	Sml.toString(second.host.sharedState, "SharedState"),
	[[SharedState: {
	'Build': {
		'LinkDependencies': []
		'ModuleDependencies': {}
		'RunArguments': []
		'RunExecutable': '/target/bin/program'
		'RuntimeDependencies': []
		'TargetFile': '/target/bin/program'
	}
	'Language': 'C++'
	'Version': '1.0'
}]]
)

-- The first pass only scans when there is something to scan
local first = run({}, pass1, { operation })
expectEqual(#first.preprocessorOperations, 1)
expectEqual(#first.operations, 0)
expectEqual(#run({}, pass1, {}).operations, 1)
expectEqual(#run({ EnableScanDependencies = false }, pass1, { operation }).operations, 1)

-- Missing properties use the defaults
local defaults = getArguments({})
expectEqual(defaults.optimizationLevel, "None")
expectEqual(defaults.generateSourceDebugInfo, false)
expectEqual(defaults.enableWarningsAsErrors, true)
expectEqual(#defaults.sourceFiles, 0)

-- Provided properties replace the defaults
local custom = getArguments({
	OptimizationLevel = "Speed",
	GenerateSourceDebugInfo = true,
	EnableWarningsAsErrors = false,
	Source = { { File = "a.cpp", Root = "./", Module = "A", IsInterface = true } :: Sml.Table },
	LinkLibraries = { "a.lib", "b.lib", "a.lib" },
	LinkDependencies = { "./b.lib", "c.lib" },
})
expectEqual(custom.optimizationLevel, "Speed")
expectEqual(custom.generateSourceDebugInfo, true)
expectEqual(custom.enableWarningsAsErrors, false)
expectEqual(custom.sourceFiles[1].File.text, "./a.cpp")
expectEqual(custom.sourceFiles[1].IsInterface, true)
expectEqual(#custom.linkDependencies, 3)
expectEqual(custom.linkDependencies[3].text, "./c.lib")

-- An unsupported system is skipped
local skipped = run({ TargetSystems = { "Win32" } }, pass2, {})
expectEqual(skipped.logs[1], "Target System is not supported: Linux")
expectEqual(#skipped.operations, 0)

-- Invalid state is reported before anything is built
local function expectRunError(expected: string, properties: Sml.Table)
	local success, message = pcall(run :: (...any) -> ...unknown, properties, pass2, {})
	expectEqual(success, false)
	expectEqual(tostring(message), expected)
end
expectRunError("Missing the tools for compiler: GCC", { Compiler = "GCC" })
expectRunError("SML property [ActiveState.Build.TargetType] has unknown value 'Exe'", {
	TargetType = "Exe",
})
expectRunError("SML property [ActiveState.Build.Source[1].Root] is required", {
	Source = { { File = "a.cpp" } :: Sml.Table },
})

print("All build task tests passed")

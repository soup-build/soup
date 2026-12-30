--!strict
-- <copyright file="build-engine.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The interface of the build engine and the compilers. The implementations are not ported.

local BuildState = require("./build-state")
local Path = require("../soup/path")
local Sml = require("../soup/sml")

type Path = Path.Path

export type BuildArguments = {
	targetName: string,
	targetArchitecture: string,
	targetSystem: string,
	targetType: "Executable" | "WindowsApplication" | "StaticLibrary" | "DynamicLibrary",
	languageStandard: "CPP11" | "CPP14" | "CPP17" | "CPP20" | "CPP23" | "CPP26",
	sourceRootDirectory: Path,
	targetRootDirectory: Path,
	objectDirectory: Path,
	binaryDirectory: Path,
	resourceFile: Path?,
	sourceFiles: { BuildState.SourceFile },
	assemblySourceFiles: { Path },
	publicHeaderSets: { BuildState.HeaderFileSet },
	includeDirectories: { Path },
	publicIncludes: { Path },
	moduleDependencies: { [string]: Path },
	platformLinkDependencies: { Path },
	linkDependencies: { Path },
	libraryPaths: { Path },
	runtimeDependencies: { Path },
	preprocessorDefinitions: { string },
	optimizationLevel: "None" | "Speed" | "Size",
	generateSourceDebugInfo: boolean,
	enableWarningsAsErrors: boolean,
	disabledWarnings: { string },
	customProperties: { [string]: Sml.Value },
}

export type BuildOperation = {
	title: string,
	executable: Path,
	arguments: { string },
	workingDirectory: Path,
	declaredInput: { Path },
	declaredOutput: { Path },
}

export type BuildResult = {
	buildOperations: { BuildOperation },
	moduleDependencies: { [string]: Path },
	linkDependencies: { Path },
	internalLinkDependencies: { Path },
	runtimeDependencies: { Path },
	publicIncludes: { Path },
	targetFile: Path?,
}

-- The other members of a compiler are only used by the engine
export type Compiler = { read name: string }

export type BuildEngine = {
	-- Scan the source files for module dependencies
	read executePass1: (arguments: BuildArguments) -> { BuildOperation },
	-- Compile and link
	read executePass2: (arguments: BuildArguments) -> BuildResult,
}

-- Creates the parts that are not ported
export type Factory = {
	read clang: (tools: BuildState.Clang) -> Compiler,
	read gcc: (tools: BuildState.GCC) -> Compiler,
	read msvc: (tools: BuildState.MSVC) -> Compiler,
	read engine: (compiler: Compiler, soup: BuildState.Context) -> BuildEngine,
}

return nil

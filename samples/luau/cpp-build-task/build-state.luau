--!strict
-- <copyright file="build-state.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The build state that the C++ build task reads and writes

local Sml = require("../soup/sml")
local Soup = require("../soup/soup")

local Paths = Sml.list(Sml.path)
local Strings = Sml.list(Sml.string)

local SourceFile = Sml.openObject({
	File = Sml.path,
	Root = Sml.path,
	Module = Sml.optional(Sml.string),
	Partition = Sml.optional(Sml.string),
	IsInterface = Sml.optional(Sml.boolean),
	Imports = Sml.optional(Strings),
})

local HeaderFileSet = Sml.openObject({
	Root = Sml.path,
	Target = Sml.optional(Sml.path),
	Files = Paths,
})

local Build = Sml.openObject({
	-- Target
	Architecture = Sml.string,
	System = Sml.string,
	Compiler = Sml.enum({ Clang = true, GCC = true, MSVC = true }),
	TargetName = Sml.string,
	TargetType = Sml.enum({
		Executable = true,
		WindowsApplication = true,
		StaticLibrary = true,
		DynamicLibrary = true,
	}),
	TargetSystems = Sml.optional(Strings),

	-- Directories
	SourceRootDirectory = Sml.path,
	TargetRootDirectory = Sml.path,
	ObjectDirectory = Sml.path,
	BinaryDirectory = Sml.path,

	-- Source
	Source = Sml.optional(Sml.list(SourceFile)),
	AssemblySource = Sml.optional(Paths),
	ResourcesFile = Sml.optional(Sml.path),
	PublicHeaderSets = Sml.optional(Sml.list(HeaderFileSet)),
	IncludeDirectories = Sml.optional(Paths),
	PublicIncludes = Sml.optional(Paths),

	-- Compile
	LanguageStandard = Sml.enum({
		CPP11 = true,
		CPP14 = true,
		CPP17 = true,
		CPP20 = true,
		CPP23 = true,
		CPP26 = true,
	}),
	OptimizationLevel = Sml.optional(Sml.enum({ None = true, Speed = true, Size = true })),
	PreprocessorDefinitions = Sml.optional(Strings),
	GenerateSourceDebugInfo = Sml.optional(Sml.boolean),
	EnableScanDependencies = Sml.optional(Sml.boolean),
	EnableWarningsAsErrors = Sml.optional(Sml.boolean),
	DisabledWarnings = Sml.optional(Strings),
	CustomCompilerProperties = Sml.optional(Sml.map(Sml.value)),

	-- Dependencies
	ModuleDependencies = Sml.optional(Sml.map(Sml.path)),
	RuntimeDependencies = Sml.optional(Paths),
	LinkDependencies = Sml.optional(Paths),
	LinkLibraries = Sml.optional(Paths),
	LibraryPaths = Sml.optional(Paths),
	PlatformLibraries = Sml.optional(Paths),

	-- Set by the build task for other stages
	InternalLinkDependencies = Sml.optional(Paths),
})

local Clang = Sml.openObject({
	Version = Sml.integer,
	Archiver = Sml.path,
	CppCompiler = Sml.path,
	CppScanner = Sml.optional(Sml.path),
})

local GCC = Sml.openObject({
	CppCompiler = Sml.path,
})

local MSVC = Sml.openObject({
	ClToolPath = Sml.path,
	LinkToolPath = Sml.path,
	LibToolPath = Sml.path,
	RCToolPath = Sml.path,
	MLToolPath = Sml.path,
})

-- The state for the packages that depend on this one. Everything is optional because it starts
-- out empty.
local SharedBuild = Sml.openObject({
	ModuleDependencies = Sml.optional(Sml.map(Sml.path)),
	RuntimeDependencies = Sml.optional(Paths),
	LinkDependencies = Sml.optional(Paths),
	PublicIncludes = Sml.optional(Paths),
	TargetFile = Sml.optional(Sml.path),
	RunExecutable = Sml.optional(Sml.path),
	RunArguments = Sml.optional(Strings),
})

local GlobalState = Sml.openObject({
	-- Only present in the second pass
	Preprocessors = Sml.optional(Sml.value),
})
local ActiveState = Sml.openObject({
	Build = Build,
	Clang = Sml.optional(Clang),
	GCC = Sml.optional(GCC),
	MSVC = Sml.optional(MSVC),
})
local SharedState = Sml.openObject({
	Language = Sml.optional(Sml.string),
	Version = Sml.optional(Sml.version),
	Build = Sml.optional(SharedBuild),
})

export type SourceFile = Sml.TypeOf<typeof(SourceFile)>
export type HeaderFileSet = Sml.TypeOf<typeof(HeaderFileSet)>
export type Build = Sml.TypeOf<typeof(Build)>
export type Clang = Sml.TypeOf<typeof(Clang)>
export type GCC = Sml.TypeOf<typeof(GCC)>
export type MSVC = Sml.TypeOf<typeof(MSVC)>
export type SharedBuild = Sml.TypeOf<typeof(SharedBuild)>
export type ActiveState = Sml.TypeOf<typeof(ActiveState)>

export type Context = Soup.Context<
	Sml.TypeOf<typeof(GlobalState)>,
	ActiveState,
	Sml.TypeOf<typeof(SharedState)>
>

return table.freeze({
	GlobalState = GlobalState,
	ActiveState = ActiveState,
	SharedState = SharedState,
})

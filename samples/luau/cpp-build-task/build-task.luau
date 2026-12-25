--!strict
-- <copyright file="build-task.luau" company="Soup">
-- Copyright (c) Soup. All rights reserved.
-- </copyright>

-- The Luau version of code/extension/tasks/build-task.wren in soup-cpp

local BuildEngine = require("./build-engine")
local BuildState = require("./build-state")
local Path = require("../soup/path")
local Soup = require("../soup/soup")

type Path = Path.Path

local function toStrings(paths: { Path }): { string }
	local result: { string } = {}
	for _, path in paths do
		table.insert(result, path.text)
	end
	return result
end

-- Combine the lists and keep the first of every path
local function combineUnique(...: { Path }?): { Path }
	local known: { [string]: boolean } = {}
	local result: { Path } = {}
	for _, paths in { ... } do
		for _, path in paths do
			if not known[path.text] then
				known[path.text] = true
				table.insert(result, path)
			end
		end
	end
	return result
end

local function createArguments(build: BuildState.Build): BuildEngine.BuildArguments
	return {
		targetName = build.TargetName,
		targetArchitecture = build.Architecture,
		targetSystem = build.System,
		targetType = build.TargetType,
		languageStandard = build.LanguageStandard,
		sourceRootDirectory = build.SourceRootDirectory,
		targetRootDirectory = build.TargetRootDirectory,
		objectDirectory = build.ObjectDirectory,
		binaryDirectory = build.BinaryDirectory,
		resourceFile = build.ResourcesFile,
		sourceFiles = build.Source or {},
		assemblySourceFiles = build.AssemblySource or {},
		publicHeaderSets = build.PublicHeaderSets or {},
		includeDirectories = build.IncludeDirectories or {},
		publicIncludes = build.PublicIncludes or {},
		moduleDependencies = build.ModuleDependencies or {},
		platformLinkDependencies = build.PlatformLibraries or {},
		linkDependencies = combineUnique(build.LinkLibraries, build.LinkDependencies),
		libraryPaths = build.LibraryPaths or {},
		runtimeDependencies = combineUnique(build.RuntimeDependencies),
		preprocessorDefinitions = build.PreprocessorDefinitions or {},
		optimizationLevel = build.OptimizationLevel or "None",
		generateSourceDebugInfo = build.GenerateSourceDebugInfo == true,
		enableWarningsAsErrors = build.EnableWarningsAsErrors ~= false,
		disabledWarnings = build.DisabledWarnings or {},
		customProperties = build.CustomCompilerProperties or {},
	}
end

local function createCompiler(
	factory: BuildEngine.Factory,
	state: BuildState.ActiveState
): BuildEngine.Compiler
	local name = state.Build.Compiler
	if name == "Clang" and state.Clang then
		return factory.clang(state.Clang)
	elseif name == "GCC" and state.GCC then
		return factory.gcc(state.GCC)
	elseif name == "MSVC" and state.MSVC then
		return factory.msvc(state.MSVC)
	end
	error(`Missing the tools for compiler: {name}`, 0)
end

-- Create the task. The factory provides the parts that are not ported.
local function createBuildTask(factory: BuildEngine.Factory): Soup.SoupTask
	return Soup.task({
		name = "BuildTask",
		runBefore = {},
		runAfter = {},

		globalState = BuildState.GlobalState,
		activeState = BuildState.ActiveState,
		sharedState = BuildState.SharedState,

		evaluate = function(soup: BuildState.Context)
			local build = soup.activeState.Build
			local shared = soup.sharedState

			-- Set the language and version so consumers can process this shared state
			shared.Language = "C++"
			shared.Version = { major = 1, minor = 0 }

			-- Check if this build should skip this system
			if build.TargetSystems and not table.find(build.TargetSystems, build.System) then
				soup.info(`Target System is not supported: {build.System}`)
				return
			end

			local arguments = createArguments(build)
			soup.info(`Using Compiler: {build.Compiler}`)
			local engine = factory.engine(createCompiler(factory, soup.activeState), soup)

			-- Scan for module dependencies in the first pass
			local isPass1 = soup.globalState.Preprocessors == nil
			if isPass1 and build.EnableScanDependencies ~= false then
				local operations = engine.executePass1(arguments)
				for _, operation in operations do
					soup.createPreprocessorOperation({
						title = operation.title,
						executable = operation.executable.text,
						arguments = operation.arguments,
						workingDirectory = operation.workingDirectory.text,
						declaredInput = toStrings(operation.declaredInput),
					})
				end

				-- Without preprocessor operations we can skip to the real build
				if #operations > 0 then
					soup.info("Build Generate Done")
					return
				end
			end

			local result = engine.executePass2(arguments)

			-- Pass along internal state for other stages to gain access
			build.InternalLinkDependencies = result.internalLinkDependencies

			-- Always pass along required input to shared build tasks
			local sharedBuild: BuildState.SharedBuild = shared.Build or {}
			shared.Build = sharedBuild
			sharedBuild.ModuleDependencies = result.moduleDependencies
			sharedBuild.RuntimeDependencies = result.runtimeDependencies
			sharedBuild.LinkDependencies = result.linkDependencies
			if result.targetFile then
				sharedBuild.TargetFile = result.targetFile
				sharedBuild.RunExecutable = result.targetFile
				sharedBuild.RunArguments = {}
			end
			if #result.publicIncludes > 0 then
				sharedBuild.PublicIncludes = result.publicIncludes
			end

			-- Register the build operations
			for _, operation in result.buildOperations do
				soup.createOperation({
					title = operation.title,
					executable = operation.executable.text,
					arguments = operation.arguments,
					workingDirectory = operation.workingDirectory.text,
					declaredInput = toStrings(operation.declaredInput),
					declaredOutput = toStrings(operation.declaredOutput),
				})
			end

			soup.info("Build Generate Done")
		end,
	})
end

return createBuildTask

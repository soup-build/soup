// <copyright file="build-runner-test-harness.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

export module Soup.Core.Tests:BuildRunnerTestHarness;

import :ScriptedEvaluateEngine;
import :TestHelpers;

import Opal;
import Soup.Core;
import Soup.SML;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::SML;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace Soup::Core::Build::UnitTests {
	/// <summary>
	/// Runs the build runner on a single package with the state of an earlier build
	/// in a mock file system and collects what the build did
	/// </summary>
	export class BuildRunnerTestHarness {
	public:
		struct ResultsScenario {
			std::vector<std::string> Logs;
			std::vector<std::string> EvaluateRequests;
			std::vector<std::string> FileSystemRequests;
			std::optional<OperationResults> SavedResults;
			bool BuildFailed = false;
		};

		struct GenerateInputScenario {
			ResultsScenario Build;
			ValueTable SavedInput;
			bool WasInputOutdated = false;
		};

		static std::chrono::time_point<std::chrono::file_clock> ToFileTime(
			std::chrono::sys_seconds time) {
			return std::chrono::clock_cast<std::chrono::file_clock>(time);
		}

		static std::stringstream SerializeGraph(
			OperationId operationId,
			FileSystemState &fileSystemState,
			bool hasPreprocessor,
			const std::string &argument = "Arguments") {
			auto generateResult =
				GenerateResult(CreateGraph(operationId, argument), hasPreprocessor);
			auto files = std::set<FileId>();
			auto content = std::stringstream();
			GenerateResultWriter::Serialize(generateResult, files, fileSystemState, content);
			return content;
		}

		/// <summary>
		/// Build a package that has one operation in its saved graph
		/// </summary>
		/// <param name="resultsTime">Write time of the saved results, no file when empty</param>
		/// <param name="graphTime">Write time of the saved operation graph</param>
		/// <param name="generate">The generate step, it may replace the graph</param>
		/// <param name="evaluate">The evaluate step of the package operations</param>
		/// <param name="previousResults">The results saved with the graph, defaults to one for
		/// operation 1</param>
		static ResultsScenario RunResultsScenario(
			std::optional<std::chrono::time_point<std::chrono::file_clock>> resultsTime,
			std::chrono::time_point<std::chrono::file_clock> graphTime,
			std::function<bool(MockFileSystem &, FileSystemState &)> generate,
			std::function<bool(OperationGraph &, OperationResults &)> evaluate,
			std::optional<OperationResults> previousResults = std::nullopt) {
			auto graphFile =
				Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/generate-phase1.bgr");
			auto resultsFile =
				Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/evaluate-phase1.bor");

			auto steps = std::vector<std::function<bool(
				MockFileSystem &, FileSystemState &, OperationGraph &, OperationResults &)>>();
			steps.push_back(
				[&](MockFileSystem &fileSystem,
					FileSystemState &fileSystemState,
					OperationGraph &,
					OperationResults &) { return generate(fileSystem, fileSystemState); });
			steps.push_back([&](MockFileSystem &,
								FileSystemState &,
								OperationGraph &operationGraph,
								OperationResults &operationResults) {
				return evaluate(operationGraph, operationResults);
			});

			return RunScenario(
				[&](MockFileSystem &fileSystem, FileSystemState &fileSystemState) {
					fileSystem.CreateMockFile(
						graphFile,
						std::make_shared<MockFile>(
							SerializeGraph(1, fileSystemState, false), graphTime));
					if (resultsTime.has_value()) {
						auto savedResults =
							previousResults.has_value()
								? std::move(previousResults.value())
								: OperationResults(
									  {{1,
										OperationResult(
											true,
											ToFileTime(sys_days{January / 9 / 2024} + 12h),
											{},
											{},
											{},
											std::nullopt)}});
						fileSystem.CreateMockFile(
							resultsFile,
							std::make_shared<MockFile>(
								SerializeResults(savedResults, fileSystemState),
								resultsTime.value()));
					}
				},
				std::move(steps),
				resultsFile,
				{
					Path("C:/WorkingDirectory/my-package/recipe.sml"),
				});
		}

		/// <summary>
		/// Build a package that has a preprocessor: one operation in the saved phase 1
		/// graph with results that are good, and one operation with id 2 in the saved
		/// phase 2 graph. The runner evaluates the phase 1 generate, the preprocessor
		/// operations, the phase 2 generate and then the phase 2 operations. Nothing
		/// runs in any of them.
		/// </summary>
		/// <param name="resultsTime">Write time of the saved phase 2 evaluate results.</param>
		/// <param name="graphTime">Write time of the saved phase 2 operation graph.</param>
		static ResultsScenario RunPhase2ResultsScenario(
			std::chrono::time_point<std::chrono::file_clock> resultsTime,
			std::chrono::time_point<std::chrono::file_clock> graphTime) {
			auto soupDirectory = Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/");
			auto phase1GraphFile = soupDirectory + Path("./generate-phase1.bgr");
			auto phase1ResultsFile = soupDirectory + Path("./evaluate-phase1.bor");
			auto phase2GraphFile = soupDirectory + Path("./generate-phase2.bog");
			auto phase2ResultsFile = soupDirectory + Path("./evaluate-phase2.bor");
			auto previousResult = OperationResult(
				true, ToFileTime(sys_days{January / 9 / 2024} + 12h), {}, {}, {}, std::nullopt);

			auto steps = std::vector<std::function<bool(
				MockFileSystem &, FileSystemState &, OperationGraph &, OperationResults &)>>();
			for (auto i = 0; i < 4; i++) {
				steps.push_back(
					[](MockFileSystem &, FileSystemState &, OperationGraph &, OperationResults &) {
						return false;
					});
			}

			return RunScenario(
				[&](MockFileSystem &fileSystem, FileSystemState &fileSystemState) {
					// Phase 1 results are newer than the phase 1 graph
					fileSystem.CreateMockFile(
						phase1GraphFile,
						std::make_shared<MockFile>(
							SerializeGraph(1, fileSystemState, true),
							ToFileTime(sys_days{January / 9 / 2024} + 10h)));
					fileSystem.CreateMockFile(
						phase1ResultsFile,
						std::make_shared<MockFile>(
							SerializeResults(
								OperationResults({{1, previousResult}}), fileSystemState),
							ToFileTime(sys_days{January / 9 / 2024} + 11h)));
					fileSystem.CreateMockFile(
						phase2GraphFile,
						std::make_shared<MockFile>(
							SerializePhase2Graph(2, fileSystemState), graphTime));
					fileSystem.CreateMockFile(
						phase2ResultsFile,
						std::make_shared<MockFile>(
							SerializeResults(
								OperationResults({{2, previousResult}}), fileSystemState),
							resultsTime));
				},
				std::move(steps),
				phase2ResultsFile,
				{
					Path("C:/WorkingDirectory/my-package/recipe.sml"),
				});
		}

		/// <summary>
		/// The generate input a build of the package saves
		/// </summary>
		/// <param name="fileNames">The files in the root of the package.</param>
		static ValueTable CreateGenerateInput(const std::vector<std::string> &fileNames) {
			auto fileSystemList = ValueList();
			for (auto &fileName : fileNames)
				fileSystemList.push_back(fileName);

			return ValueTable(
				{
					{"Dependencies", ValueTable()},
					{"EvaluateMacros",
					 ValueTable(
						 {
							 {"/(PACKAGE_my-package)/",
							  std::string("C:/WorkingDirectory/my-package/")},
							 {"/(TARGET_my-package)/",
							  std::string("C:/WorkingDirectory/my-package/out/HASH1/")},
						 })},
					{"EvaluateReadAccess",
					 ValueList(
						 {
							 std::string("/(PACKAGE_my-package)/"),
							 std::string("/(TARGET_my-package)/"),
						 })},
					{"EvaluateWriteAccess",
					 ValueList(
						 {
							 std::string("/(TARGET_my-package)/"),
						 })},
					{"GenerateMacros", ValueTable()},
					{"GenerateSubGraphMacros", ValueTable()},
					{"GlobalState",
					 ValueTable(
						 {
							 {"Context",
							  ValueTable(
								  {
									  {"HostPlatform", std::string("FakePlatform")},
									  {"PackageDirectory", std::string("/(PACKAGE_my-package)/")},
									  {"TargetDirectory", std::string("/(TARGET_my-package)/")},
								  })},
							 {"Dependencies", ValueTable()},
							 {"FileSystem", std::move(fileSystemList)},
							 {"Parameters", ValueTable()},
						 })},
					{"PackageRoot", std::string("C:/WorkingDirectory/my-package/")},
					{"UserDataPath", std::string("C:/Users/Me/.soup/")},
				});
		}

		/// <summary>
		/// Build a package that was built before with another set of files. The write
		/// time of the saved generate input is already known to the file system state,
		/// the same as after the target directory is preloaded.
		/// </summary>
		/// <param name="previousFileNames">The files in the previous build.</param>
		/// <param name="currentFileNames">The files when this build starts.</param>
		static GenerateInputScenario RunGenerateInputScenario(
			const std::vector<std::string> &previousFileNames,
			const std::vector<std::string> &currentFileNames) {
			auto inputFile =
				Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/generate-input.bvt");
			auto graphFile =
				Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/generate-phase1.bgr");
			auto resultsFile =
				Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/evaluate-phase1.bor");
			auto previousInputTime = ToFileTime(sys_days{January / 9 / 2024} + 11h);
			auto previousGenerateTime = ToFileTime(sys_days{January / 9 / 2024} + 12h);
			auto currentTime = ToFileTime(sys_days{January / 9 / 2024} + 13h);

			auto packageFiles = std::vector<Path>();
			for (auto &fileName : currentFileNames)
				packageFiles.push_back(Path("C:/WorkingDirectory/my-package/" + fileName));

			auto scenario = GenerateInputScenario();
			auto steps = std::vector<std::function<bool(
				MockFileSystem &, FileSystemState &, OperationGraph &, OperationResults &)>>();
			steps.push_back([&](MockFileSystem &fileSystem,
								FileSystemState &fileSystemState,
								OperationGraph &,
								OperationResults &) {
				// Generate is observed to read its input file, so this is the check
				// that decides if it runs again
				auto checker = BuildHistoryChecker(fileSystemState);
				scenario.WasInputOutdated =
					checker.IsOutdated(previousGenerateTime, fileSystemState.ToFileId(inputFile));

				auto file = fileSystem.GetMockFile(inputFile);
				file->Content.clear();
				file->Content.seekg(0);
				scenario.SavedInput = ValueTableReader::Deserialize(file->Content);
				return false;
			});
			steps.push_back(
				[](MockFileSystem &, FileSystemState &, OperationGraph &, OperationResults &) {
					return false;
				});

			scenario.Build = RunScenario(
				[&](MockFileSystem &fileSystem, FileSystemState &fileSystemState) {
					fileSystem.CreateMockFile(
						graphFile,
						std::make_shared<MockFile>(
							SerializeGraph(1, fileSystemState, false), previousGenerateTime));

					auto content = std::stringstream();
					ValueTableWriter::Serialize(CreateGenerateInput(previousFileNames), content);
					auto file = std::make_shared<MockFile>(std::move(content), previousInputTime);
					fileSystem.CreateMockFile(inputFile, file);

					// Load the time from before the build into the cache. The mock does not
					// change the time of a file on write, so set the time a write in this
					// build gives it up front. It is only seen if the cached time is dropped.
					fileSystemState.GetLastWriteTime(fileSystemState.ToFileId(inputFile));
					file->LastWriteTime = currentTime;
				},
				std::move(steps),
				resultsFile,
				packageFiles);

			return scenario;
		}

	private:
		static OperationGraph CreateGraph(
			OperationId operationId, const std::string &argument = "Arguments") {
			return OperationGraph(
				{
					operationId,
				},
				{
					OperationInfo(
						operationId,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/WorkingDirectory/my-package/"),
							Path("./Command.exe"),
							{argument}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
		}

		static std::stringstream SerializePhase2Graph(
			OperationId operationId, FileSystemState &fileSystemState) {
			auto files = std::set<FileId>();
			auto content = std::stringstream();
			OperationGraphWriter::Serialize(
				CreateGraph(operationId), files, fileSystemState, content);
			return content;
		}

		static std::stringstream SerializeResults(
			const OperationResults &results, FileSystemState &fileSystemState) {
			auto files = std::set<FileId>();
			auto content = std::stringstream();
			OperationResultsWriter::Serialize(results, files, fileSystemState, content);
			return content;
		}

		/// <summary>
		/// Build the package with the saved state the test sets up. The generate
		/// operation of phase 1 has a saved successful result of its own.
		/// </summary>
		/// <param name="setupFiles">Creates the saved graphs and results.</param>
		/// <param name="steps">What each evaluate request does, in order.</param>
		/// <param name="resultsFile">The results file to read back after the build.</param>
		/// <param name="packageFiles">The files in the package when the build starts.</param>
		static ResultsScenario RunScenario(
			std::function<void(MockFileSystem &, FileSystemState &)> setupFiles,
			std::vector<std::function<bool(
				MockFileSystem &, FileSystemState &, OperationGraph &, OperationResults &)>> steps,
			const Path &resultsFile,
			const std::vector<Path> &packageFiles) {
			auto generateResultsFile =
				Path("C:/WorkingDirectory/my-package/out/HASH1/.soup/generate-phase1.bor");

			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				0,
				std::unordered_map<FileId, Path>({}),
				TestHelpers::BuildDirectoryLookup(packageFiles),
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({}));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/HASH1/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			auto previousResult = OperationResult(
				true, ToFileTime(sys_days{January / 9 / 2024} + 12h), {}, {}, {}, std::nullopt);

			fileSystem->CreateMockFile(
				generateResultsFile,
				std::make_shared<MockFile>(
					SerializeResults(OperationResults({{1, previousResult}}), fileSystemState)));
			setupFiles(*fileSystem, fileSystemState);

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			auto arguments = RecipeBuildArguments();
			arguments.Parallelization = 1;
			arguments.HostPlatform = "FakePlatform";
			arguments.WorkingDirectory = Path("C:/WorkingDirectory/my-package/");
			auto userDataPath = Path("C:/Users/Me/.soup/");
			auto systemReadAccess = std::vector<Path>({
				Path("C:/FakeSystem/"),
			});
			auto recipeCache = RecipeCache(
				{
					{"C:/WorkingDirectory/my-package/recipe.sml",
					 Recipe(RecipeTable(
						 {
							 {"Name", "my-package"},
							 {"Language", "C++|1"},
						 }))},
				});
			auto packageProvider = PackageProvider(
				1,
				PackageGraphLookupMap(
					{
						{1, PackageGraph(1, 1, ValueTable())},
					}),
				PackageLookupMap(
					{
						{1,
						 PackageInfo(
							 1,
							 PackageName(std::nullopt, "my-package"),
							 std::nullopt,
							 Path("C:/WorkingDirectory/my-package/"),
							 &recipeCache.GetRecipe(
								 Path("C:/WorkingDirectory/my-package/recipe.sml")),
							 PackageChildrenMap())},
					}),
				PackageTargetDirectories(
					{{1, {{1, Path("C:/WorkingDirectory/my-package/out/HASH1/")}}}}));

			auto evaluateEngine = ScriptedEvaluateEngine();
			for (auto &step : steps) {
				evaluateEngine.Steps.push_back(
					[&](OperationGraph &operationGraph, OperationResults &operationResults) {
						return step(*fileSystem, fileSystemState, operationGraph, operationResults);
					});
			}

			auto uut = BuildRunner(
				arguments,
				userDataPath,
				systemReadAccess,
				recipeCache,
				packageProvider,
				evaluateEngine,
				fileSystemState);

			auto scenario = ResultsScenario();
			try {
				uut.Execute();
			} catch (const BuildFailedException &) {
				scenario.BuildFailed = true;
			}

			scenario.Logs = testListener->GetMessages();
			scenario.EvaluateRequests = evaluateEngine.Requests;
			scenario.FileSystemRequests = fileSystem->GetRequests();
			if (fileSystem->Exists(resultsFile)) {
				auto file = fileSystem->GetMockFile(resultsFile);
				file->Content.clear();
				file->Content.seekg(0);
				scenario.SavedResults =
					OperationResultsReader::Deserialize(file->Content, fileSystemState);
			}

			return scenario;
		}
	};
}

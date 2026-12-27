// <copyright file="build-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <chrono>
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

export module Soup.Core.Tests:BuildTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace Soup::Core::UnitTests {
	export class BuildTests {
	public:
		// [[Fact]]
		void Execute_NoDependencies() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			// Create the Recipe to build
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'my-package'
					Language: (C++@0.8)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'cpp'
					Language: (Wren@1)
					Version: 0.8.2
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'wren'
					Language: (Wren@1)
					Version: 0.5.4
				)")));

			// Create the package lock
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						'C++': {
							'my-package': { Version: '../my-package/', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|cpp': {
									Version: 0.8.2
									Digest: 'fake:soup-cpp'
								}
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						Wren: {
							'soup|cpp': { Version: './', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|wren': {
									Version: 0.5.4
									Digest: 'fake:soup-wren'
									Artifacts: {
										FakePlatform: 'fake:soup-wren-artifact'
									}
								}
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			auto fileSystemState = FileSystemState();

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Emulate generate phase
			monitorProcessManager->RegisterExecuteCallback(
				std::format(
					"CreateMonitorProcess: 2 [C:/WorkingDirectory/my-package/] {0} true "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
					"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
					GetGenerateExePath()),
				[&](Monitor::ISystemAccessMonitor & /*monitor*/) {
					auto myPackageGenerateResult = GenerateResult(
						OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()),
						false);
					auto myPackageFiles = std::set<FileId>();
					auto myPackageGenerateResultContent = std::stringstream();
					GenerateResultWriter::Serialize(
						myPackageGenerateResult,
						myPackageFiles,
						fileSystemState,
						myPackageGenerateResultContent);
					fileSystem->CreateMockFile(
						Path(
							"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
							"generate-phase1.bgr"),
						std::make_shared<MockFile>(std::move(myPackageGenerateResultContent)));
				});

			monitorProcessManager->RegisterExecuteCallback(
				std::format(
					"CreateMonitorProcess: 1 [C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/] {0} "
					"true "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/ Environment [2] 1 0 AllowedRead [7] "
					"AllowedWrite [1]",
					GetGenerateExePath()),
				[&](Monitor::ISystemAccessMonitor & /*monitor*/) {
					auto soupCppGenerateResult = GenerateResult(
						OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()),
						false);
					auto soupCppFiles = std::set<FileId>();
					auto soupCppGenerateResultContent = std::stringstream();
					GenerateResultWriter::Serialize(
						soupCppGenerateResult,
						soupCppFiles,
						fileSystemState,
						soupCppGenerateResultContent);
					fileSystem->CreateMockFile(
						Path(
							"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
							"WhSd9nSIoVKW/.soup/generate-phase1.bgr"),
						std::make_shared<MockFile>(std::move(soupCppGenerateResultContent)));
				});

			auto hostPlatform = "FakePlatform";

			auto arguments = RecipeBuildArguments();
			arguments.Parallelization = 1;
			arguments.HostPlatform = hostPlatform;
			arguments.WorkingDirectory = Path("C:/WorkingDirectory/my-package/");

			auto systemReadAccess = std::vector<Path>({
				Path("C:/fake/system/"),
			});

			// Load user config state
			auto userDataPath = Build::Constants::GetSoupUserDataPath();
			auto recipeCache = RecipeCache();

			auto packageProvider = Build::LoadBuildGraph(
				arguments.WorkingDirectory,
				std::nullopt,
				arguments.GlobalParameters,
				userDataPath,
				hostPlatform,
				recipeCache);

			Build::Execute(
				packageProvider, std::move(arguments), userDataPath, systemReadAccess, recipeCache);

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Load PackageLock: C:/WorkingDirectory/my-package/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/WorkingDirectory/my-package/recipe.sml",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"DIAG: Load PackageLock: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"INFO: Skip loading sub graph for prebuilt package",
					"DIAG: 0>Package was prebuilt: soup|wren",
					"DIAG: 2>Running Build: [Wren]soup|cpp",
					"INFO: 2>Build 'soup|cpp'",
					"INFO: 2>Preload Directory Missing: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"INFO: 2>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"INFO: 2>Generate result file does not exist",
					"INFO: 2>Phase1 no previous graph",
					"INFO: 2>Create Directory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"INFO: 2>Check outdated generate input file: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"INFO: 2>Value Table file does not exist",
					"INFO: 2>Save Generate Input file",
					"INFO: 2>Checking for existing Generate Operation Results",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"INFO: 2>Operation results file does not exist",
					"INFO: 2>No previous results found",
					"DIAG: 2>Build evaluation start 1",
					"DIAG: 2>Worker thread start 1",
					"DIAG: 2>Check for previous operation invocation",
					"INFO: 2>Operation has no successful previous invocation",
					"HIGH: 2>Generate Core: [Wren]soup|cpp",
					std::format(
						"DIAG: 2>Execute: [C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/] {0} "
						"true "
						"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
						"WhSd9nSIoVKW/.soup/",
						GetGenerateExePath()),
					"DIAG: 2>Allowed Read Access:",
					std::format("DIAG: 2>{0}", GetRuntimeLibraryPath()),
					"DIAG: 2>C:/Users/Me/.soup/local-user-config.sml",
					"DIAG: 2>C:/Windows/",
					"DIAG: 2>C:/Program Files/dotnet/",
					"DIAG: 2>C:/Users/Me/.soup/artifacts/Wren/soup/wren/0.5.4/soup-wren-artifact/",
					"DIAG: 2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 2>Allowed Write Access:",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 2>Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: 2>Worker thread end 1",
					"DIAG: 2>Build evaluation end",
					"INFO: 2>Save operation results",
					"INFO: 2>Loading updated Generate Phase 1 Result",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"DIAG: 2>Map previous operation graph observed results",
					"INFO: 2>Create Directory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"DIAG: 2>Build evaluation skipped",
					"INFO: 2>Nothing to do.",
					"DIAG: 1>Running Build: [C++]my-package",
					"INFO: 1>Build 'my-package'",
					"INFO: 1>Preload Directory Missing: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"INFO: 1>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"INFO: 1>Generate result file does not exist",
					"INFO: 1>Phase1 no previous graph",
					"INFO: 1>Create Directory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"INFO: 1>Check outdated generate input file: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"INFO: 1>Value Table file does not exist",
					"INFO: 1>Save Generate Input file",
					"INFO: 1>Checking for existing Generate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"INFO: 1>Operation results file does not exist",
					"INFO: 1>No previous results found",
					"DIAG: 1>Build evaluation start 1",
					"DIAG: 1>Worker thread start 1",
					"DIAG: 1>Check for previous operation invocation",
					"INFO: 1>Operation has no successful previous invocation",
					"HIGH: 1>Generate Core: [C++]my-package",
					std::format(
						"DIAG: 1>Execute: [C:/WorkingDirectory/my-package/] {0} true "
						"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
						GetGenerateExePath()),
					"DIAG: 1>Allowed Read Access:",
					std::format("DIAG: 1>{0}", GetRuntimeLibraryPath()),
					"DIAG: 1>C:/Users/Me/.soup/local-user-config.sml",
					"DIAG: 1>C:/Windows/",
					"DIAG: 1>C:/Program Files/dotnet/",
					"DIAG: "
					"1>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 1>C:/WorkingDirectory/my-package/",
					"DIAG: 1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"DIAG: 1>Allowed Write Access:",
					"DIAG: 1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"DIAG: 1>Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: 1>Worker thread end 1",
					"DIAG: 1>Build evaluation end",
					"INFO: 1>Save operation results",
					"INFO: 1>Loading updated Generate Phase 1 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"DIAG: 1>Map previous operation graph observed results",
					"INFO: 1>Create Directory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"DIAG: 1>Build evaluation skipped",
					"INFO: 1>Nothing to do.",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentDirectory",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/package-lock.sml",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/recipe.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"Exists: C:/WorkingDirectory/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/cpp/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/root-recipe.sml",
					"Exists: C:/Users/Me/root-recipe.sml",
					"Exists: C:/Users/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"TryGetDirectoryFilesLastWriteTime: C:/WorkingDirectory/my-package/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"CreateDirectory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"OpenWriteBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"OpenWriteBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"CreateDirectory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"CreateDirectory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"OpenWriteBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"OpenWriteBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"CreateDirectory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentProcessFileName",
					"GetCurrentProcessFileName",
				}),
				processManager->GetRequests(),
				"Verify process manager requests match expected.");

			Assert::AreEqual(
				std::vector<std::string>({
					std::format(
						"CreateMonitorProcess: 1 [C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/] "
						"{0} true "
						"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
						"WhSd9nSIoVKW/.soup/ Environment [2] 1 0 AllowedRead [7] "
						"AllowedWrite [1]",
						GetGenerateExePath()),
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
					std::format(
						"CreateMonitorProcess: 2 [C:/WorkingDirectory/my-package/] {0} true "
						"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
						"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
						GetGenerateExePath()),
					"ProcessStart: 2",
					"WaitForExit: 2",
					"GetStandardOutput: 2",
					"GetStandardError: 2",
					"GetExitCode: 2",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");

			// Verify files
			auto myPackageGenerateInputMockFile = fileSystem->GetMockFile(Path(
				"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
				"generate-input.bvt"));
			Assert::AreEqual(
				ValueTable(
					{
						{"Dependencies",
						 ValueTable(
							 {
								 {"Build",
								  ValueTable(
									  {
										  {"soup|cpp",
										   ValueTable(
											   {
												   {"SoupTargetDirectory",
													std::string(
														"C:/Users/Me/.soup/packages/Wren/soup/cpp/"
														"0.8.2/out/WhSd9nSIoVKW/"
														".soup/")},
											   })},
									  })},
							 })},
						{"EvaluateMacros",
						 ValueTable(
							 {
								 {"/(PACKAGE_my-package)/",
								  std::string("C:/WorkingDirectory/my-package/")},
								 {"/(TARGET_my-package)/",
								  std::string(
									  "C:/WorkingDirectory/my-package/out/"
									  "J_HqSstV55vl/")},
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
						{"GenerateMacros",
						 ValueTable(
							 {
								 {"/(BUILD_TARGET_soup|cpp)/",
								  std::string(
									  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
									  "WhSd9nSIoVKW/")},
							 })},
						{"GenerateSubGraphMacros",
						 ValueTable(
							 {
								 {"/(TARGET_soup|cpp)/", std::string("/(BUILD_TARGET_soup|cpp)/")},
							 })},
						{"GlobalState",
						 ValueTable(
							 {
								 {"Context",
								  ValueTable(
									  {
										  {"HostPlatform", std::string("FakePlatform")},
										  {"PackageDirectory",
										   std::string("/(PACKAGE_my-package)/")},
										  {"TargetDirectory", std::string("/(TARGET_my-package)/")},
									  })},
								 {"Dependencies",
								  ValueTable(
									  {
										  {"Build",
										   ValueTable(
											   {
												   {"soup|cpp",
													ValueTable(
														{
															{"Context",
															 ValueTable(
																 {
																	 {"Reference",
																	  std::string(
																		  "[Wren]soup|cpp@0.8.2")},
																	 {"TargetDirectory",
																	  std::string(
																		  "/(TARGET_soup|cpp)/")},
																 })},
														})},
											   })},
									  })},
								 {"FileSystem",
								  ValueList(
									  {
										  std::string("recipe.sml"),
									  })},
								 {"Parameters", ValueTable()},
							 })},
						{"PackageRoot", std::string("C:/WorkingDirectory/my-package/")},
						{"UserDataPath", std::string("C:/Users/Me/.soup/")},
					}),
				ValueTableReader::Deserialize(myPackageGenerateInputMockFile->Content),
				"Verify file content match expected.");

			auto myPackageGenerateResultsMockFile = fileSystem->GetMockFile(Path(
				"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
				"generate-phase1.bor"));
			auto myPackageGenerateResults = OperationResultsReader::Deserialize(
				myPackageGenerateResultsMockFile->Content, fileSystemState);

			Assert::AreEqual(
				OperationResults(
					{
						{1,
						 OperationResult(
							 true,
							 std::chrono::clock_cast<std::chrono::file_clock>(
								 std::chrono::time_point<std::chrono::system_clock>()),
							 {},
							 {},
							 std::nullopt)},
					}),
				myPackageGenerateResults,
				"Verify my package generate results content match expected.");

			auto soupCppGenerateInputMockFile = fileSystem->GetMockFile(Path(
				"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/WhSd9nSIoVKW/"
				".soup/generate-input.bvt"));
			Assert::AreEqual(
				ValueTable(
					{
						{"Dependencies",
						 ValueTable(
							 {
								 {"Build",
								  ValueTable(
									  {
										  {"soup|wren",
										   ValueTable(
											   {
												   {"SoupTargetDirectory",
													std::string(
														"C:/Users/Me/.soup/artifacts/Wren/soup/"
														"wren/0.5.4/soup-wren-artifact/.soup/")},
											   })},
									  })},
							 })},
						{"EvaluateMacros",
						 ValueTable(
							 {
								 {"/(PACKAGE_soup|cpp)/",
								  std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
								 {"/(TARGET_soup|cpp)/",
								  std::string(
									  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
									  "WhSd9nSIoVKW/")},
							 })},
						{"EvaluateReadAccess",
						 ValueList(
							 {
								 std::string("/(PACKAGE_soup|cpp)/"),
								 std::string("/(TARGET_soup|cpp)/"),
							 })},
						{"EvaluateWriteAccess",
						 ValueList(
							 {
								 std::string("/(TARGET_soup|cpp)/"),
							 })},
						{"GenerateMacros",
						 ValueTable(
							 {
								 {"/(BUILD_TARGET_soup|wren)/",
								  std::string(
									  "C:/Users/Me/.soup/artifacts/Wren/soup/wren/0.5.4/"
									  "soup-wren-artifact/")},
							 })},
						{"GenerateSubGraphMacros",
						 ValueTable(
							 {
								 {"/(TARGET_soup|wren)/",
								  std::string("/(BUILD_TARGET_soup|wren)/")},
							 })},
						{"GlobalState",
						 ValueTable(
							 {
								 {"Context",
								  ValueTable(
									  {
										  {"HostPlatform", std::string("FakePlatform")},
										  {"PackageDirectory", std::string("/(PACKAGE_soup|cpp)/")},
										  {"TargetDirectory", std::string("/(TARGET_soup|cpp)/")},
									  })},
								 {"Dependencies",
								  ValueTable(
									  {
										  {"Build",
										   ValueTable(
											   {
												   {"soup|wren",
													ValueTable(
														{
															{"Context",
															 ValueTable(
																 {
																	 {"Reference",
																	  std::string(
																		  "[Wren]soup|wren@0.5.4")},
																	 {"TargetDirectory",
																	  std::string(
																		  "/(TARGET_soup|wren)/")},
																 })},
														})},
											   })},
									  })},
								 {"FileSystem",
								  ValueList(
									  {
										  std::string("recipe.sml"),
									  })},
								 {"Parameters",
								  ValueTable(
									  {
										  {"System", std::string("FakePlatform")},
									  })},
							 })},
						{"PackageRoot",
						 std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
						{"UserDataPath", std::string("C:/Users/Me/.soup/")},
					}),
				ValueTableReader::Deserialize(soupCppGenerateInputMockFile->Content),
				"Verify file content match expected.");

			auto soupCppGenerateResultsMockFile = fileSystem->GetMockFile(Path(
				"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/WhSd9nSIoVKW/"
				".soup/generate-phase1.bor"));
			auto soupCppGenerateResults = OperationResultsReader::Deserialize(
				soupCppGenerateResultsMockFile->Content, fileSystemState);

			Assert::AreEqual(
				OperationResults(
					{
						{1,
						 OperationResult(
							 true,
							 std::chrono::clock_cast<std::chrono::file_clock>(
								 std::chrono::time_point<std::chrono::system_clock>()),
							 {},
							 {},
							 std::nullopt)},
					}),
				soupCppGenerateResults,
				"Verify my package generate results content match expected.");
		}

		// [[Fact]]
		void Execute_NoDependencies_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			fileSystem->CreateMockFile(
				Path(GetGenerateExePath()),
				std::make_shared<MockFile>(std::chrono::clock_cast<std::chrono::file_clock>(
					std::chrono::sys_days{January / 9 / 2024} + 11h + 3min + 4s)));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/J_HqSstV55vl/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			// Create the Recipe to build
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'my-package'
					Language: (C++@0.8)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'cpp'
					Language: (Wren@1)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'wren'
					Language: (Wren@1)
					Version: 0.5.4
				)")));

			// Create the package lock
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						'C++': {
							'my-package': { Version: '../my-package/', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|cpp': { Version: 0.8.2 }
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						Wren: {
							'soup|cpp': { Version: './', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|wren': {
									Version: 0.5.4
									Digest: 'fake:soup-wren'
									Artifacts: {
										FakePlatform: 'fake:soup-wren-artifact'
									}
								}
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			auto fileSystemState = FileSystemState();

			auto myPackageGenerateResult = GenerateResult(
				OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()), false);
			auto myPackageFiles = std::set<FileId>();
			auto myPackageGenerateResultContent = std::stringstream();
			GenerateResultWriter::Serialize(
				myPackageGenerateResult,
				myPackageFiles,
				fileSystemState,
				myPackageGenerateResultContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr"),
				std::make_shared<MockFile>(std::move(myPackageGenerateResultContent)));

			auto soupCppGenerateResult = GenerateResult(
				OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()), false);
			auto soupCppFiles = std::set<FileId>();
			auto soupCppGenerateResultContent = std::stringstream();
			GenerateResultWriter::Serialize(
				soupCppGenerateResult, soupCppFiles, fileSystemState, soupCppGenerateResultContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr"),
				std::make_shared<MockFile>(std::move(soupCppGenerateResultContent)));

			auto soupCppGenerateInput = ValueTable(
				{
					{"Dependencies",
					 ValueTable(
						 {
							 {"Build",
							  ValueTable(
								  {
									  {"soup|wren",
									   ValueTable(
										   {
											   {"SoupTargetDirectory",
												std::string(
													"C:/Users/Me/.soup/artifacts/Wren/soup/wren/"
													"0.5.4/soup-wren-artifact/.soup/")},
										   })},
								  })},
						 })},
					{"EvaluateMacros",
					 ValueTable(
						 {
							 {"/(PACKAGE_soup|cpp)/",
							  std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
							 {"/(TARGET_soup|cpp)/",
							  std::string(
								  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
								  "WhSd9nSIoVKW/")},
						 })},
					{"EvaluateReadAccess",
					 ValueList(
						 {
							 std::string("/(PACKAGE_soup|cpp)/"),
							 std::string("/(TARGET_soup|cpp)/"),
						 })},
					{"EvaluateWriteAccess",
					 ValueList(
						 {
							 std::string("/(TARGET_soup|cpp)/"),
						 })},
					{"GenerateMacros",
					 ValueTable(
						 {
							 {"/(BUILD_TARGET_soup|wren)/",
							  std::string(
								  "C:/Users/Me/.soup/artifacts/Wren/soup/wren/0.5.4/"
								  "soup-wren-artifact/")},
						 })},
					{"GenerateSubGraphMacros",
					 ValueTable(
						 {
							 {"/(TARGET_soup|wren)/", std::string("/(BUILD_TARGET_soup|wren)/")},
						 })},
					{"GlobalState",
					 ValueTable(
						 {
							 {"Context",
							  ValueTable(
								  {
									  {"HostPlatform", std::string("FakePlatform")},
									  {"PackageDirectory", std::string("/(PACKAGE_soup|cpp)/")},
									  {"TargetDirectory", std::string("/(TARGET_soup|cpp)/")},
								  })},
							 {"Dependencies",
							  ValueTable(
								  {
									  {"Build",
									   ValueTable(
										   {
											   {"soup|wren",
												ValueTable(
													{
														{"Context",
														 ValueTable(
															 {
																 {"Reference",
																  std::string(
																	  "[Wren]soup|wren@0.5.4")},
																 {"TargetDirectory",
																  std::string(
																	  "/(TARGET_soup|wren)/")},
															 })},
													})},
										   })},
								  })},
							 {"FileSystem",
							  ValueList(
								  {
									  std::string("recipe.sml"),
								  })},
							 {"Parameters",
							  ValueTable(
								  {
									  {"System", std::string("FakePlatform")},
								  })},
						 })},
					{"PackageRoot", std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
					{"UserDataPath", std::string("C:/Users/Me/.soup/")},
				});
			auto soupCppGenerateInputContent = std::stringstream();
			ValueTableWriter::Serialize(soupCppGenerateInput, soupCppGenerateInputContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt"),
				std::make_shared<MockFile>(std::move(soupCppGenerateInputContent)));

			auto myPackageGenerateInput = ValueTable(
				{
					{"Dependencies",
					 ValueTable(
						 {
							 {"Build",
							  ValueTable(
								  {
									  {"soup|cpp",
									   ValueTable(
										   {
											   {"SoupTargetDirectory",
												std::string(
													"C:/Users/Me/.soup/packages/Wren/soup/cpp/"
													"0.8.2/out/WhSd9nSIoVKW/"
													".soup/")},
										   })},
								  })},
						 })},
					{"EvaluateMacros",
					 ValueTable(
						 {
							 {"/(PACKAGE_my-package)/",
							  std::string("C:/WorkingDirectory/my-package/")},
							 {"/(TARGET_my-package)/",
							  std::string(
								  "C:/WorkingDirectory/my-package/out/"
								  "J_HqSstV55vl/")},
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
					{"GenerateMacros",
					 ValueTable(
						 {
							 {"/(BUILD_TARGET_soup|cpp)/",
							  std::string(
								  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
								  "WhSd9nSIoVKW/")},
						 })},
					{"GenerateSubGraphMacros",
					 ValueTable(
						 {
							 {"/(TARGET_soup|cpp)/", std::string("/(BUILD_TARGET_soup|cpp)/")},
						 })},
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
							 {"Dependencies",
							  ValueTable(
								  {
									  {"Build",
									   ValueTable(
										   {
											   {"soup|cpp",
												ValueTable(
													{
														{"Context",
														 ValueTable(
															 {
																 {"Reference",
																  std::string(
																	  "[Wren]soup|cpp@0.8.2")},
																 {"TargetDirectory",
																  std::string(
																	  "/(TARGET_soup|cpp)/")},
															 })},
													})},
										   })},
								  })},
							 {"FileSystem",
							  ValueList(
								  {
									  std::string("recipe.sml"),
								  })},
							 {"Parameters", ValueTable()},
						 })},
					{"PackageRoot", std::string("C:/WorkingDirectory/my-package/")},
					{"UserDataPath", std::string("C:/Users/Me/.soup/")},
				});
			auto myPackageGenerateInputContent = std::stringstream();
			ValueTableWriter::Serialize(myPackageGenerateInput, myPackageGenerateInputContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt"),
				std::make_shared<MockFile>(std::move(myPackageGenerateInputContent)));

			auto myPackageGenerateResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days{January / 9 / 2024} + 12h + 35min + 34s),
						 {},
						 {},
						 std::nullopt)},
				});
			auto myPackageGenerateResultsContent = std::stringstream();
			auto myPackageGenerateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				myPackageGenerateResults,
				myPackageGenerateResultsFiles,
				fileSystemState,
				myPackageGenerateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor"),
				std::make_shared<MockFile>(std::move(myPackageGenerateResultsContent)));

			auto soupCppGenerateResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days{January / 9 / 2024} + 12h + 13min + 23s),
						 {},
						 {},
						 std::nullopt)},
				});
			auto soupCppGenerateResultsContent = std::stringstream();
			auto soupCppGenerateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				soupCppGenerateResults,
				soupCppGenerateResultsFiles,
				fileSystemState,
				soupCppGenerateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor"),
				std::make_shared<MockFile>(std::move(soupCppGenerateResultsContent)));

			auto soupCppEvaluateResults = OperationResults();
			auto soupCppEvaluateResultsContent = std::stringstream();
			auto soupCppEvaluateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				soupCppEvaluateResults,
				soupCppEvaluateResultsFiles,
				fileSystemState,
				soupCppEvaluateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor"),
				std::make_shared<MockFile>(std::move(soupCppEvaluateResultsContent)));

			auto myPackageEvaluateResults = OperationResults();
			auto myPackageEvaluateResultsContent = std::stringstream();
			auto myPackageEvaluateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				myPackageEvaluateResults,
				myPackageEvaluateResultsFiles,
				fileSystemState,
				myPackageEvaluateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor"),
				std::make_shared<MockFile>(std::move(myPackageEvaluateResultsContent)));

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			auto hostPlatform = "FakePlatform";

			auto arguments = RecipeBuildArguments();
			arguments.Parallelization = 1;
			arguments.HostPlatform = hostPlatform;
			arguments.WorkingDirectory = Path("C:/WorkingDirectory/my-package/");

			auto systemReadAccess = std::vector<Path>({
				Path("C:/fake/system/"),
			});

			// Load user config state
			auto userDataPath = Build::Constants::GetSoupUserDataPath();
			auto recipeCache = RecipeCache();

			auto packageProvider = Build::LoadBuildGraph(
				arguments.WorkingDirectory,
				std::nullopt,
				arguments.GlobalParameters,
				userDataPath,
				hostPlatform,
				recipeCache);

			Build::Execute(
				packageProvider, std::move(arguments), userDataPath, systemReadAccess, recipeCache);

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Load PackageLock: C:/WorkingDirectory/my-package/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/WorkingDirectory/my-package/recipe.sml",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"DIAG: Load PackageLock: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"INFO: Skip loading sub graph for prebuilt package",
					"DIAG: 0>Package was prebuilt: soup|wren",
					"DIAG: 2>Running Build: [Wren]soup|cpp",
					"INFO: 2>Build 'soup|cpp'",
					"INFO: 2>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"INFO: 2>Phase1 previous graph found",
					"INFO: 2>Checking for existing Evaluate Operation Results",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor",
					"INFO: 2>Phase1 previous results found",
					"INFO: 2>Check outdated generate input file: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"INFO: 2>Checking for existing Generate Operation Results",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"INFO: 2>Previous results found",
					"DIAG: 2>Build evaluation start 1",
					"DIAG: 2>Worker thread start 1",
					"DIAG: 2>Check for previous operation invocation",
					"DIAG: 2>Previous successful result 2024-01-09 12:13:23.000000",
					"INFO: 2>Up to date",
					"INFO: 2>Generate Core: [Wren]soup|cpp",
					"DIAG: 2>Worker thread end 1",
					"DIAG: 2>Build evaluation end",
					"DIAG: 2>Build evaluation skipped",
					"INFO: 2>Nothing to do.",
					"DIAG: 1>Running Build: [C++]my-package",
					"INFO: 1>Build 'my-package'",
					"INFO: 1>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"INFO: 1>Phase1 previous graph found",
					"INFO: 1>Checking for existing Evaluate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor",
					"INFO: 1>Phase1 previous results found",
					"INFO: 1>Check outdated generate input file: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"INFO: 1>Checking for existing Generate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"INFO: 1>Previous results found",
					"DIAG: 1>Build evaluation start 1",
					"DIAG: 1>Worker thread start 1",
					"DIAG: 1>Check for previous operation invocation",
					"DIAG: 1>Previous successful result 2024-01-09 12:35:34.000000",
					"INFO: 1>Up to date",
					"INFO: 1>Generate Core: [C++]my-package",
					"DIAG: 1>Worker thread end 1",
					"DIAG: 1>Build evaluation end",
					"DIAG: 1>Build evaluation skipped",
					"INFO: 1>Nothing to do.",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>(),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentDirectory",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/package-lock.sml",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/recipe.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"Exists: C:/WorkingDirectory/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/cpp/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/root-recipe.sml",
					"Exists: C:/Users/Me/root-recipe.sml",
					"Exists: C:/Users/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"TryGetDirectoryFilesLastWriteTime: C:/WorkingDirectory/my-package/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					std::format("TryGetLastWriteTime: {0}", GetGenerateExePath()),
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentProcessFileName",
					"GetCurrentProcessFileName",
				}),
				processManager->GetRequests(),
				"Verify process manager requests match expected.");

			Assert::AreEqual(
				std::vector<std::string>(),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_NoDependencies_HasPreprocessors() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			// Create the Recipe to build
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'my-package'
					Language: (C++@0.8)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'cpp'
					Language: (Wren@1)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'wren'
					Language: (Wren@1)
					Version: 0.5.4
				)")));

			// Create the package lock
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						'C++': {
							'my-package': { Version: '../my-package/', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|cpp': { Version: 0.8.2 }
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						Wren: {
							'soup|cpp': { Version: './', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|wren': {
									Version: 0.5.4
									Digest: 'fake:soup-wren'
									Artifacts: {
										FakePlatform: 'fake:soup-wren-artifact'
									}
								}
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			auto fileSystemState = FileSystemState();

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Emulate generate phase
			monitorProcessManager->RegisterExecuteCallback(
				std::format(
					"CreateMonitorProcess: 2 [C:/WorkingDirectory/my-package/] {0} true "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
					"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
					GetGenerateExePath()),
				[&](Monitor::ISystemAccessMonitor & /*monitor*/) {
					auto myPackageGenerateResult = GenerateResult(
						OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()),
						true);
					auto myPackageFiles = std::set<FileId>();
					auto myPackageGenerateResultContent = std::stringstream();
					GenerateResultWriter::Serialize(
						myPackageGenerateResult,
						myPackageFiles,
						fileSystemState,
						myPackageGenerateResultContent);
					fileSystem->CreateMockFile(
						Path(
							"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
							"generate-phase1.bgr"),
						std::make_shared<MockFile>(std::move(myPackageGenerateResultContent)));
				});

			monitorProcessManager->RegisterExecuteCallback(
				std::format(
					"CreateMonitorProcess: 3 [C:/WorkingDirectory/my-package/] {0} false "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
					"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
					GetGenerateExePath()),
				[&](Monitor::ISystemAccessMonitor & /*monitor*/) {
					auto myPackageOperationGraph =
						OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>());
					auto myPackageFiles = std::set<FileId>();
					auto myPackageOperationGraphContent = std::stringstream();
					OperationGraphWriter::Serialize(
						myPackageOperationGraph,
						myPackageFiles,
						fileSystemState,
						myPackageOperationGraphContent);
					fileSystem->CreateMockFile(
						Path(
							"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
							"generate-phase2.bog"),
						std::make_shared<MockFile>(std::move(myPackageOperationGraphContent)));
				});

			monitorProcessManager->RegisterExecuteCallback(
				std::format(
					"CreateMonitorProcess: 1 [C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/] {0} "
					"true "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/ Environment [2] 1 0 AllowedRead [7] "
					"AllowedWrite [1]",
					GetGenerateExePath()),
				[&](Monitor::ISystemAccessMonitor & /*monitor*/) {
					auto soupCppGenerateResult = GenerateResult(
						OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()),
						false);
					auto soupCppFiles = std::set<FileId>();
					auto soupCppGenerateResultContent = std::stringstream();
					GenerateResultWriter::Serialize(
						soupCppGenerateResult,
						soupCppFiles,
						fileSystemState,
						soupCppGenerateResultContent);
					fileSystem->CreateMockFile(
						Path(
							"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
							"WhSd9nSIoVKW/.soup/generate-phase1.bgr"),
						std::make_shared<MockFile>(std::move(soupCppGenerateResultContent)));
				});

			auto hostPlatform = "FakePlatform";

			auto arguments = RecipeBuildArguments();
			arguments.Parallelization = 1;
			arguments.HostPlatform = hostPlatform;
			arguments.WorkingDirectory = Path("C:/WorkingDirectory/my-package/");

			auto systemReadAccess = std::vector<Path>({
				Path("C:/fake/system/"),
			});

			// Load user config state
			auto userDataPath = Build::Constants::GetSoupUserDataPath();
			auto recipeCache = RecipeCache();

			auto packageProvider = Build::LoadBuildGraph(
				arguments.WorkingDirectory,
				std::nullopt,
				arguments.GlobalParameters,
				userDataPath,
				hostPlatform,
				recipeCache);

			Build::Execute(
				packageProvider, std::move(arguments), userDataPath, systemReadAccess, recipeCache);

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Load PackageLock: C:/WorkingDirectory/my-package/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/WorkingDirectory/my-package/recipe.sml",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"DIAG: Load PackageLock: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"INFO: Skip loading sub graph for prebuilt package",
					"DIAG: 0>Package was prebuilt: soup|wren",
					"DIAG: 2>Running Build: [Wren]soup|cpp",
					"INFO: 2>Build 'soup|cpp'",
					"INFO: 2>Preload Directory Missing: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"INFO: 2>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"INFO: 2>Generate result file does not exist",
					"INFO: 2>Phase1 no previous graph",
					"INFO: 2>Create Directory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"INFO: 2>Check outdated generate input file: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"INFO: 2>Value Table file does not exist",
					"INFO: 2>Save Generate Input file",
					"INFO: 2>Checking for existing Generate Operation Results",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"INFO: 2>Operation results file does not exist",
					"INFO: 2>No previous results found",
					"DIAG: 2>Build evaluation start 1",
					"DIAG: 2>Worker thread start 1",
					"DIAG: 2>Check for previous operation invocation",
					"INFO: 2>Operation has no successful previous invocation",
					"HIGH: 2>Generate Core: [Wren]soup|cpp",
					std::format(
						"DIAG: 2>Execute: [C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/] {0} "
						"true "
						"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
						"WhSd9nSIoVKW/.soup/",
						GetGenerateExePath()),
					"DIAG: 2>Allowed Read Access:",
					std::format("DIAG: 2>{0}", GetRuntimeLibraryPath()),
					"DIAG: 2>C:/Users/Me/.soup/local-user-config.sml",
					"DIAG: 2>C:/Windows/",
					"DIAG: 2>C:/Program Files/dotnet/",
					"DIAG: 2>C:/Users/Me/.soup/artifacts/Wren/soup/wren/0.5.4/soup-wren-artifact/",
					"DIAG: 2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 2>Allowed Write Access:",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 2>Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: 2>Worker thread end 1",
					"DIAG: 2>Build evaluation end",
					"INFO: 2>Save operation results",
					"INFO: 2>Loading updated Generate Phase 1 Result",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"DIAG: 2>Map previous operation graph observed results",
					"INFO: 2>Create Directory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"DIAG: 2>Build evaluation skipped",
					"INFO: 2>Nothing to do.",
					"DIAG: 1>Running Build: [C++]my-package",
					"INFO: 1>Build 'my-package'",
					"INFO: 1>Preload Directory Missing: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"INFO: 1>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"INFO: 1>Generate result file does not exist",
					"INFO: 1>Phase1 no previous graph",
					"INFO: 1>Create Directory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"INFO: 1>Check outdated generate input file: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"INFO: 1>Value Table file does not exist",
					"INFO: 1>Save Generate Input file",
					"INFO: 1>Checking for existing Generate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"INFO: 1>Operation results file does not exist",
					"INFO: 1>No previous results found",
					"DIAG: 1>Build evaluation start 1",
					"DIAG: 1>Worker thread start 1",
					"DIAG: 1>Check for previous operation invocation",
					"INFO: 1>Operation has no successful previous invocation",
					"HIGH: 1>Generate Core: [C++]my-package",
					std::format(
						"DIAG: 1>Execute: [C:/WorkingDirectory/my-package/] {0} true "
						"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
						GetGenerateExePath()),
					"DIAG: 1>Allowed Read Access:",
					std::format("DIAG: 1>{0}", GetRuntimeLibraryPath()),
					"DIAG: 1>C:/Users/Me/.soup/local-user-config.sml",
					"DIAG: 1>C:/Windows/",
					"DIAG: 1>C:/Program Files/dotnet/",
					"DIAG: "
					"1>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 1>C:/WorkingDirectory/my-package/",
					"DIAG: 1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"DIAG: 1>Allowed Write Access:",
					"DIAG: 1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"DIAG: 1>Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: 1>Worker thread end 1",
					"DIAG: 1>Build evaluation end",
					"INFO: 1>Save operation results",
					"INFO: 1>Loading updated Generate Phase 1 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"DIAG: 1>Map previous operation graph observed results",
					"INFO: 1>Create Directory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"DIAG: 1>Build evaluation skipped",
					"INFO: 1>Check outdated generate input file: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"INFO: 1>Checking for existing Generate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bor",
					"INFO: 1>Operation results file does not exist",
					"INFO: 1>No previous results found",
					"DIAG: 1>Build evaluation start 1",
					"DIAG: 1>Worker thread start 1",
					"DIAG: 1>Check for previous operation invocation",
					"INFO: 1>Operation has no successful previous invocation",
					"HIGH: 1>Generate Core: [C++]my-package",
					std::format(
						"DIAG: 1>Execute: [C:/WorkingDirectory/my-package/] {0} false "
						"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
						GetGenerateExePath()),
					"DIAG: 1>Allowed Read Access:",
					std::format("DIAG: 1>{0}", GetRuntimeLibraryPath()),
					"DIAG: 1>C:/Users/Me/.soup/local-user-config.sml",
					"DIAG: 1>C:/Windows/",
					"DIAG: 1>C:/Program Files/dotnet/",
					"DIAG: "
					"1>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"DIAG: 1>C:/WorkingDirectory/my-package/",
					"DIAG: 1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"DIAG: 1>Allowed Write Access:",
					"DIAG: 1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"DIAG: 1>Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: 1>Worker thread end 1",
					"DIAG: 1>Build evaluation end",
					"INFO: 1>Save operation results",
					"INFO: 1>Load update Generate Phase 2 Result",
					"DIAG: 1>Map previous operation graph observed results",
					"INFO: 1>Create Directory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"DIAG: 1>Build evaluation skipped",
					"INFO: 1>Nothing to do.",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
					"GetCurrentTime",
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentDirectory",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/package-lock.sml",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/recipe.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"Exists: C:/WorkingDirectory/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/cpp/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/root-recipe.sml",
					"Exists: C:/Users/Me/root-recipe.sml",
					"Exists: C:/Users/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"TryGetDirectoryFilesLastWriteTime: C:/WorkingDirectory/my-package/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"CreateDirectory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"OpenWriteBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"OpenWriteBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"CreateDirectory: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"CreateDirectory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"OpenWriteBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"OpenWriteBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"CreateDirectory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bor",
					"OpenWriteBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bor",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bog",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"CreateDirectory: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentProcessFileName",
					"GetCurrentProcessFileName",
					"GetCurrentProcessFileName",
				}),
				processManager->GetRequests(),
				"Verify process manager requests match expected.");

			Assert::AreEqual(
				std::vector<std::string>({
					std::format(
						"CreateMonitorProcess: 1 [C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/] "
						"{0} true "
						"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
						"WhSd9nSIoVKW/.soup/ Environment [2] 1 0 AllowedRead [7] "
						"AllowedWrite [1]",
						GetGenerateExePath()),
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
					std::format(
						"CreateMonitorProcess: 2 [C:/WorkingDirectory/my-package/] {0} true "
						"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
						"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
						GetGenerateExePath()),
					"ProcessStart: 2",
					"WaitForExit: 2",
					"GetStandardOutput: 2",
					"GetStandardError: 2",
					"GetExitCode: 2",
					std::format(
						"CreateMonitorProcess: 3 [C:/WorkingDirectory/my-package/] {0} false "
						"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
						"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
						GetGenerateExePath()),
					"ProcessStart: 3",
					"WaitForExit: 3",
					"GetStandardOutput: 3",
					"GetStandardError: 3",
					"GetExitCode: 3",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");

			// Verify files
			auto myPackageGenerateInputMockFile = fileSystem->GetMockFile(Path(
				"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
				"generate-input.bvt"));
			Assert::AreEqual(
				ValueTable(
					{
						{"Dependencies",
						 ValueTable(
							 {
								 {"Build",
								  ValueTable(
									  {
										  {"soup|cpp",
										   ValueTable(
											   {
												   {"SoupTargetDirectory",
													std::string(
														"C:/Users/Me/.soup/packages/Wren/soup/cpp/"
														"0.8.2/out/WhSd9nSIoVKW/"
														".soup/")},
											   })},
									  })},
							 })},
						{"EvaluateMacros",
						 ValueTable(
							 {
								 {"/(PACKAGE_my-package)/",
								  std::string("C:/WorkingDirectory/my-package/")},
								 {"/(TARGET_my-package)/",
								  std::string(
									  "C:/WorkingDirectory/my-package/out/"
									  "J_HqSstV55vl/")},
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
						{"GenerateMacros",
						 ValueTable(
							 {
								 {"/(BUILD_TARGET_soup|cpp)/",
								  std::string(
									  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
									  "WhSd9nSIoVKW/")},
							 })},
						{"GenerateSubGraphMacros",
						 ValueTable(
							 {
								 {"/(TARGET_soup|cpp)/", std::string("/(BUILD_TARGET_soup|cpp)/")},
							 })},
						{"GlobalState",
						 ValueTable(
							 {
								 {"Context",
								  ValueTable(
									  {
										  {"HostPlatform", std::string("FakePlatform")},
										  {"PackageDirectory",
										   std::string("/(PACKAGE_my-package)/")},
										  {"TargetDirectory", std::string("/(TARGET_my-package)/")},
									  })},
								 {"Dependencies",
								  ValueTable(
									  {
										  {"Build",
										   ValueTable(
											   {
												   {"soup|cpp",
													ValueTable(
														{
															{"Context",
															 ValueTable(
																 {
																	 {"Reference",
																	  std::string(
																		  "[Wren]soup|cpp@0.8.2")},
																	 {"TargetDirectory",
																	  std::string(
																		  "/(TARGET_soup|cpp)/")},
																 })},
														})},
											   })},
									  })},
								 {"FileSystem",
								  ValueList(
									  {
										  std::string("recipe.sml"),
									  })},
								 {"Parameters", ValueTable()},
							 })},
						{"PackageRoot", std::string("C:/WorkingDirectory/my-package/")},
						{"UserDataPath", std::string("C:/Users/Me/.soup/")},
					}),
				ValueTableReader::Deserialize(myPackageGenerateInputMockFile->Content),
				"Verify file content match expected.");

			auto myPackageGenerateResultsMockFile = fileSystem->GetMockFile(Path(
				"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
				"generate-phase1.bor"));
			auto myPackageGenerateResults = OperationResultsReader::Deserialize(
				myPackageGenerateResultsMockFile->Content, fileSystemState);

			Assert::AreEqual(
				OperationResults(
					{
						{1,
						 OperationResult(
							 true,
							 std::chrono::clock_cast<std::chrono::file_clock>(
								 std::chrono::time_point<std::chrono::system_clock>()),
							 {},
							 {},
							 std::nullopt)},
					}),
				myPackageGenerateResults,
				"Verify my package generate results content match expected.");

			auto soupCppGenerateInputMockFile = fileSystem->GetMockFile(Path(
				"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/WhSd9nSIoVKW/"
				".soup/generate-input.bvt"));
			Assert::AreEqual(
				ValueTable(
					{
						{"Dependencies",
						 ValueTable(
							 {
								 {"Build",
								  ValueTable(
									  {
										  {"soup|wren",
										   ValueTable(
											   {
												   {"SoupTargetDirectory",
													std::string(
														"C:/Users/Me/.soup/artifacts/Wren/soup/"
														"wren/0.5.4/soup-wren-artifact/.soup/")},
											   })},
									  })},
							 })},
						{"EvaluateMacros",
						 ValueTable(
							 {
								 {"/(PACKAGE_soup|cpp)/",
								  std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
								 {"/(TARGET_soup|cpp)/",
								  std::string(
									  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
									  "WhSd9nSIoVKW/")},
							 })},
						{"EvaluateReadAccess",
						 ValueList(
							 {
								 std::string("/(PACKAGE_soup|cpp)/"),
								 std::string("/(TARGET_soup|cpp)/"),
							 })},
						{"EvaluateWriteAccess",
						 ValueList(
							 {
								 std::string("/(TARGET_soup|cpp)/"),
							 })},
						{"GenerateMacros",
						 ValueTable(
							 {
								 {"/(BUILD_TARGET_soup|wren)/",
								  std::string(
									  "C:/Users/Me/.soup/artifacts/Wren/soup/wren/0.5.4/"
									  "soup-wren-artifact/")},
							 })},
						{"GenerateSubGraphMacros",
						 ValueTable(
							 {
								 {"/(TARGET_soup|wren)/",
								  std::string("/(BUILD_TARGET_soup|wren)/")},
							 })},
						{"GlobalState",
						 ValueTable(
							 {
								 {"Context",
								  ValueTable(
									  {
										  {"HostPlatform", std::string("FakePlatform")},
										  {"PackageDirectory", std::string("/(PACKAGE_soup|cpp)/")},
										  {"TargetDirectory", std::string("/(TARGET_soup|cpp)/")},
									  })},
								 {"Dependencies",
								  ValueTable(
									  {
										  {"Build",
										   ValueTable(
											   {
												   {"soup|wren",
													ValueTable(
														{
															{"Context",
															 ValueTable(
																 {
																	 {"Reference",
																	  std::string(
																		  "[Wren]soup|wren@0.5.4")},
																	 {"TargetDirectory",
																	  std::string(
																		  "/(TARGET_soup|wren)/")},
																 })},
														})},
											   })},
									  })},
								 {"FileSystem",
								  ValueList(
									  {
										  std::string("recipe.sml"),
									  })},
								 {"Parameters",
								  ValueTable(
									  {
										  {"System", std::string("FakePlatform")},
									  })},
							 })},
						{"PackageRoot",
						 std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
						{"UserDataPath", std::string("C:/Users/Me/.soup/")},
					}),
				ValueTableReader::Deserialize(soupCppGenerateInputMockFile->Content),
				"Verify file content match expected.");

			auto soupCppGenerateResultsMockFile = fileSystem->GetMockFile(Path(
				"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/WhSd9nSIoVKW/"
				".soup/generate-phase1.bor"));
			auto soupCppGenerateResults = OperationResultsReader::Deserialize(
				soupCppGenerateResultsMockFile->Content, fileSystemState);

			Assert::AreEqual(
				OperationResults(
					{
						{1,
						 OperationResult(
							 true,
							 std::chrono::clock_cast<std::chrono::file_clock>(
								 std::chrono::time_point<std::chrono::system_clock>()),
							 {},
							 {},
							 std::nullopt)},
					}),
				soupCppGenerateResults,
				"Verify my package generate results content match expected.");
		}

		// [[Fact]]
		void Execute_NoDependencies_HasPreprocessors_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			fileSystem->CreateMockFile(
				Path(GetGenerateExePath()),
				std::make_shared<MockFile>(std::chrono::clock_cast<std::chrono::file_clock>(
					std::chrono::sys_days{January / 9 / 2024} + 11h + 3min + 4s)));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/J_HqSstV55vl/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path("C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/"),
				std::make_shared<MockDirectory>(std::vector<Path>({
					Path("./recipe.sml"),
				})));

			fileSystem->CreateMockDirectory(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			fileSystem->CreateMockDirectory(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/"),
				std::make_shared<MockDirectory>(std::vector<Path>({})));

			// Create the Recipe to build
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'my-package'
					Language: (C++@0.8)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'cpp'
					Language: (Wren@1)
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'wren'
					Language: (Wren@1)
					Version: 0.5.4
				)")));

			// Create the package lock
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						'C++': {
							'my-package': { Version: '../my-package/', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|cpp': { Version: 0.8.2 }
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						Wren: {
							'soup|cpp': { Version: './', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|wren': {
									Version: 0.5.4
									Digest: 'fake:soup-wren'
									Artifacts: {
										FakePlatform: 'fake:soup-wren-artifact'
									}
								}
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			auto fileSystemState = FileSystemState();

			auto myPackageGenerateResult = GenerateResult(
				OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()), true);
			auto myPackageFiles = std::set<FileId>();
			auto myPackageGenerateResultContent = std::stringstream();
			GenerateResultWriter::Serialize(
				myPackageGenerateResult,
				myPackageFiles,
				fileSystemState,
				myPackageGenerateResultContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr"),
				std::make_shared<MockFile>(std::move(myPackageGenerateResultContent)));

			auto myPackageGeneratePhase2ResultContent = std::stringstream();
			OperationGraphWriter::Serialize(
				OperationGraph(), {}, fileSystemState, myPackageGeneratePhase2ResultContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bog"),
				std::make_shared<MockFile>(std::move(myPackageGeneratePhase2ResultContent)));

			auto soupCppGenerateResult = GenerateResult(
				OperationGraph(std::vector<OperationId>(), std::vector<OperationInfo>()), false);
			auto soupCppFiles = std::set<FileId>();
			auto soupCppGenerateResultContent = std::stringstream();
			GenerateResultWriter::Serialize(
				soupCppGenerateResult, soupCppFiles, fileSystemState, soupCppGenerateResultContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr"),
				std::make_shared<MockFile>(std::move(soupCppGenerateResultContent)));

			auto soupCppGenerateInput = ValueTable(
				{
					{"Dependencies",
					 ValueTable(
						 {
							 {"Build",
							  ValueTable(
								  {
									  {"soup|wren",
									   ValueTable(
										   {
											   {"SoupTargetDirectory",
												std::string(
													"C:/Users/Me/.soup/artifacts/Wren/soup/wren/"
													"0.5.4/soup-wren-artifact/.soup/")},
										   })},
								  })},
						 })},
					{"EvaluateMacros",
					 ValueTable(
						 {
							 {"/(PACKAGE_soup|cpp)/",
							  std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
							 {"/(TARGET_soup|cpp)/",
							  std::string(
								  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
								  "WhSd9nSIoVKW/")},
						 })},
					{"EvaluateReadAccess",
					 ValueList(
						 {
							 std::string("/(PACKAGE_soup|cpp)/"),
							 std::string("/(TARGET_soup|cpp)/"),
						 })},
					{"EvaluateWriteAccess",
					 ValueList(
						 {
							 std::string("/(TARGET_soup|cpp)/"),
						 })},
					{"GenerateMacros",
					 ValueTable(
						 {
							 {"/(BUILD_TARGET_soup|wren)/",
							  std::string(
								  "C:/Users/Me/.soup/artifacts/Wren/soup/wren/0.5.4/"
								  "soup-wren-artifact/")},
						 })},
					{"GenerateSubGraphMacros",
					 ValueTable(
						 {
							 {"/(TARGET_soup|wren)/", std::string("/(BUILD_TARGET_soup|wren)/")},
						 })},
					{"GlobalState",
					 ValueTable(
						 {
							 {"Context",
							  ValueTable(
								  {
									  {"HostPlatform", std::string("FakePlatform")},
									  {"PackageDirectory", std::string("/(PACKAGE_soup|cpp)/")},
									  {"TargetDirectory", std::string("/(TARGET_soup|cpp)/")},
								  })},
							 {"Dependencies",
							  ValueTable(
								  {
									  {"Build",
									   ValueTable(
										   {
											   {"soup|wren",
												ValueTable(
													{
														{"Context",
														 ValueTable(
															 {
																 {"Reference",
																  std::string(
																	  "[Wren]soup|wren@0.5.4")},
																 {"TargetDirectory",
																  std::string(
																	  "/(TARGET_soup|wren)/")},
															 })},
													})},
										   })},
								  })},
							 {"FileSystem",
							  ValueList(
								  {
									  std::string("recipe.sml"),
								  })},
							 {"Parameters",
							  ValueTable(
								  {
									  {"System", std::string("FakePlatform")},
								  })},
						 })},
					{"PackageRoot", std::string("C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/")},
					{"UserDataPath", std::string("C:/Users/Me/.soup/")},
				});
			auto soupCppGenerateInputContent = std::stringstream();
			ValueTableWriter::Serialize(soupCppGenerateInput, soupCppGenerateInputContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt"),
				std::make_shared<MockFile>(std::move(soupCppGenerateInputContent)));

			auto myPackageGenerateInput = ValueTable(
				{
					{"Dependencies",
					 ValueTable(
						 {
							 {"Build",
							  ValueTable(
								  {
									  {"soup|cpp",
									   ValueTable(
										   {
											   {"SoupTargetDirectory",
												std::string(
													"C:/Users/Me/.soup/packages/Wren/soup/cpp/"
													"0.8.2/out/WhSd9nSIoVKW/"
													".soup/")},
										   })},
								  })},
						 })},
					{"EvaluateMacros",
					 ValueTable(
						 {
							 {"/(PACKAGE_my-package)/",
							  std::string("C:/WorkingDirectory/my-package/")},
							 {"/(TARGET_my-package)/",
							  std::string(
								  "C:/WorkingDirectory/my-package/out/"
								  "J_HqSstV55vl/")},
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
					{"GenerateMacros",
					 ValueTable(
						 {
							 {"/(BUILD_TARGET_soup|cpp)/",
							  std::string(
								  "C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
								  "WhSd9nSIoVKW/")},
						 })},
					{"GenerateSubGraphMacros",
					 ValueTable(
						 {
							 {"/(TARGET_soup|cpp)/", std::string("/(BUILD_TARGET_soup|cpp)/")},
						 })},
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
							 {"Dependencies",
							  ValueTable(
								  {
									  {"Build",
									   ValueTable(
										   {
											   {"soup|cpp",
												ValueTable(
													{
														{"Context",
														 ValueTable(
															 {
																 {"Reference",
																  std::string(
																	  "[Wren]soup|cpp@0.8.2")},
																 {"TargetDirectory",
																  std::string(
																	  "/(TARGET_soup|cpp)/")},
															 })},
													})},
										   })},
								  })},
							 {"FileSystem",
							  ValueList(
								  {
									  std::string("recipe.sml"),
								  })},
							 {"Parameters", ValueTable()},
						 })},
					{"PackageRoot", std::string("C:/WorkingDirectory/my-package/")},
					{"UserDataPath", std::string("C:/Users/Me/.soup/")},
				});
			auto myPackageGenerateInputContent = std::stringstream();
			ValueTableWriter::Serialize(myPackageGenerateInput, myPackageGenerateInputContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt"),
				std::make_shared<MockFile>(std::move(myPackageGenerateInputContent)));

			auto myPackageGenerateResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days{January / 9 / 2024} + 12h + 35min + 34s),
						 {},
						 {},
						 std::nullopt)},
				});
			auto myPackageGeneratePhase1ResultsContent = std::stringstream();
			auto myPackageGeneratePhase1ResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				myPackageGenerateResults,
				myPackageGeneratePhase1ResultsFiles,
				fileSystemState,
				myPackageGeneratePhase1ResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor"),
				std::make_shared<MockFile>(std::move(myPackageGeneratePhase1ResultsContent)));

			auto myPackageGeneratePhase2ResultsContent = std::stringstream();
			auto myPackageGeneratePhase2ResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				myPackageGenerateResults,
				myPackageGeneratePhase2ResultsFiles,
				fileSystemState,
				myPackageGeneratePhase2ResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bor"),
				std::make_shared<MockFile>(std::move(myPackageGeneratePhase2ResultsContent)));

			auto soupCppGenerateResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days{January / 9 / 2024} + 12h + 13min + 23s),
						 {},
						 {},
						 std::nullopt)},
				});
			auto soupCppGenerateResultsContent = std::stringstream();
			auto soupCppGenerateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				soupCppGenerateResults,
				soupCppGenerateResultsFiles,
				fileSystemState,
				soupCppGenerateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor"),
				std::make_shared<MockFile>(std::move(soupCppGenerateResultsContent)));

			auto soupCppEvaluateResults = OperationResults();
			auto soupCppEvaluateResultsContent = std::stringstream();
			auto soupCppEvaluateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				soupCppEvaluateResults,
				soupCppEvaluateResultsFiles,
				fileSystemState,
				soupCppEvaluateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor"),
				std::make_shared<MockFile>(std::move(soupCppEvaluateResultsContent)));

			auto myPackageEvaluateResults = OperationResults();
			auto myPackageEvaluateResultsContent = std::stringstream();
			auto myPackageEvaluateResultsFiles = std::set<FileId>();
			OperationResultsWriter::Serialize(
				myPackageEvaluateResults,
				myPackageEvaluateResultsFiles,
				fileSystemState,
				myPackageEvaluateResultsContent);
			fileSystem->CreateMockFile(
				Path(
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor"),
				std::make_shared<MockFile>(std::move(myPackageEvaluateResultsContent)));

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			auto hostPlatform = "FakePlatform";

			auto arguments = RecipeBuildArguments();
			arguments.Parallelization = 1;
			arguments.HostPlatform = hostPlatform;
			arguments.WorkingDirectory = Path("C:/WorkingDirectory/my-package/");

			auto systemReadAccess = std::vector<Path>({
				Path("C:/fake/system/"),
			});

			// Load user config state
			auto userDataPath = Build::Constants::GetSoupUserDataPath();
			auto recipeCache = RecipeCache();

			auto packageProvider = Build::LoadBuildGraph(
				arguments.WorkingDirectory,
				std::nullopt,
				arguments.GlobalParameters,
				userDataPath,
				hostPlatform,
				recipeCache);

			Build::Execute(
				packageProvider, std::move(arguments), userDataPath, systemReadAccess, recipeCache);

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Load PackageLock: C:/WorkingDirectory/my-package/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/WorkingDirectory/my-package/recipe.sml",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"DIAG: Load PackageLock: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"INFO: Package lock loaded",
					"DIAG: Load Recipe: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"INFO: Skip loading sub graph for prebuilt package",
					"DIAG: 0>Package was prebuilt: soup|wren",
					"DIAG: 2>Running Build: [Wren]soup|cpp",
					"INFO: 2>Build 'soup|cpp'",
					"INFO: 2>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"INFO: 2>Phase1 previous graph found",
					"INFO: 2>Checking for existing Evaluate Operation Results",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor",
					"INFO: 2>Phase1 previous results found",
					"INFO: 2>Check outdated generate input file: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"INFO: 2>Checking for existing Generate Operation Results",
					"DIAG: "
					"2>C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					"INFO: 2>Previous results found",
					"DIAG: 2>Build evaluation start 1",
					"DIAG: 2>Worker thread start 1",
					"DIAG: 2>Check for previous operation invocation",
					"DIAG: 2>Previous successful result 2024-01-09 12:13:23.000000",
					"INFO: 2>Up to date",
					"INFO: 2>Generate Core: [Wren]soup|cpp",
					"DIAG: 2>Worker thread end 1",
					"DIAG: 2>Build evaluation end",
					"DIAG: 2>Build evaluation skipped",
					"INFO: 2>Nothing to do.",
					"DIAG: 1>Running Build: [C++]my-package",
					"INFO: 1>Build 'my-package'",
					"INFO: 1>Checking for existing Generate Phase 1 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"INFO: 1>Phase1 previous graph found",
					"INFO: 1>Checking for existing Evaluate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor",
					"INFO: 1>Phase1 previous results found",
					"INFO: 1>Checking for existing Generate Phase 2 Result",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bog",
					"INFO: 1>Phase2 previous graph found",
					"INFO: 1>Checking for existing Evaluate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase2.bor",
					"INFO: 1>Operation results file does not exist",
					"INFO: 1>Phase2 no previous results found",
					"INFO: 1>Check outdated generate input file: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"INFO: 1>Checking for existing Generate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"INFO: 1>Previous results found",
					"DIAG: 1>Build evaluation start 1",
					"DIAG: 1>Worker thread start 1",
					"DIAG: 1>Check for previous operation invocation",
					"DIAG: 1>Previous successful result 2024-01-09 12:35:34.000000",
					"INFO: 1>Up to date",
					"INFO: 1>Generate Core: [C++]my-package",
					"DIAG: 1>Worker thread end 1",
					"DIAG: 1>Build evaluation end",
					"DIAG: 1>Build evaluation skipped",
					"INFO: 1>Check outdated generate input file: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"INFO: 1>Checking for existing Generate Operation Results",
					"DIAG: "
					"1>C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bor",
					"INFO: 1>Previous results found",
					"DIAG: 1>Build evaluation start 1",
					"DIAG: 1>Worker thread start 1",
					"DIAG: 1>Check for previous operation invocation",
					"DIAG: 1>Previous successful result 2024-01-09 12:35:34.000000",
					"INFO: 1>Up to date",
					"INFO: 1>Generate Core: [C++]my-package",
					"DIAG: 1>Worker thread end 1",
					"DIAG: 1>Build evaluation end",
					"DIAG: 1>Build evaluation skipped",
					"INFO: 1>Nothing to do.",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>(),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentDirectory",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/package-lock.sml",
					"TryOpenReadBinary: C:/WorkingDirectory/my-package/recipe.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/recipe.sml",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/locks/Wren/soup/cpp/0.8.2/package-lock.sml",
					"TryOpenReadBinary: C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml",
					"Exists: C:/WorkingDirectory/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/cpp/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/soup/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/Wren/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/packages/root-recipe.sml",
					"Exists: C:/Users/Me/.soup/root-recipe.sml",
					"Exists: C:/Users/Me/root-recipe.sml",
					"Exists: C:/Users/root-recipe.sml",
					"Exists: C:/root-recipe.sml",
					"TryGetDirectoryFilesLastWriteTime: C:/WorkingDirectory/my-package/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bgr",
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/.soup/generate-phase1.bor",
					std::format("TryGetLastWriteTime: {0}", GetGenerateExePath()),
					"Exists: "
					"C:/Users/Me/.soup/packages/Wren/soup/cpp/0.8.2/out/"
					"WhSd9nSIoVKW/temp/",
					"TryGetDirectoryFilesLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase1.bor",
					"TryGetLastWriteTime: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bgr",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bog",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"evaluate-phase2.bor",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase1.bor",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-input.bvt",
					"TryOpenReadBinary: "
					"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
					"generate-phase2.bor",
					"Exists: C:/WorkingDirectory/my-package/out/J_HqSstV55vl/temp/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentProcessFileName",
					"GetCurrentProcessFileName",
					"GetCurrentProcessFileName",
				}),
				processManager->GetRequests(),
				"Verify process manager requests match expected.");

			Assert::AreEqual(
				std::vector<std::string>(),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_Generate_LeftBehind() {
			// No build extension creates the generate operation, so nothing can approve it
			Assert::IsFalse(ExecuteGenerateLeftBehind(false), "Verify it fails the build");
			Assert::IsTrue(ExecuteGenerateLeftBehind(true), "Verify the argument reaches it");
		}

	private:
		/// <summary>
		/// Build a package whose generate operation leaves a process running, returns
		/// whether the build succeeded
		/// </summary>
		bool ExecuteGenerateLeftBehind(bool warnLeftBehind) {
			// Register the test services
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			for (auto directory : {"C:/WorkingDirectory/my-package/",
								   "C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/"}) {
				fileSystem->CreateMockDirectory(
					Path(directory),
					std::make_shared<MockDirectory>(std::vector<Path>({
						Path("./recipe.sml"),
					})));
			}

			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'my-package'
					Language: (Wren@1)
				)")));
			fileSystem->CreateMockFile(
				Path("C:/Users/Me/.soup/packages/Wren/soup/wren/0.5.4/recipe.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Name: 'wren'
					Language: (Wren@1)
					Version: 0.5.4
				)")));
			fileSystem->CreateMockFile(
				Path("C:/WorkingDirectory/my-package/package-lock.sml"),
				std::make_shared<MockFile>(std::stringstream(R"(
					Version: 6
					Closure: {
						Wren: {
							'my-package': { Version: './', Build: '0', Tool: '0' }
						}
					}
					Builds: {
						0: {
							Wren: {
								'soup|wren': {
									Version: 0.5.4
									Digest: 'fake:soup-wren'
									Artifacts: {
										FakePlatform: 'fake:soup-wren-artifact'
									}
								}
							}
						}
					}
					Tools: {
						0: {}
					}
				)")));

			auto generateCommand = std::format(
				"CreateMonitorProcess: 1 [C:/WorkingDirectory/my-package/] {0} true "
				"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/ "
				"Environment [2] 1 0 AllowedRead [7] AllowedWrite [1]",
				GetGenerateExePath());
			monitorProcessManager->RegisterLeftBehindProcesses(
				generateCommand, {{100, "helper.exe"}});
			monitorProcessManager->RegisterExecuteCallback(
				generateCommand, [&](Monitor::ISystemAccessMonitor & /*monitor*/) {
					auto content = std::stringstream();
					GenerateResultWriter::Serialize(
						GenerateResult(OperationGraph(), false), {}, FileSystemState(), content);
					fileSystem->CreateMockFile(
						Path(
							"C:/WorkingDirectory/my-package/out/J_HqSstV55vl/.soup/"
							"generate-phase1.bgr"),
						std::make_shared<MockFile>(std::move(content)));
				});

			auto arguments = RecipeBuildArguments();
			arguments.Parallelization = 1;
			arguments.HostPlatform = "FakePlatform";
			arguments.WorkingDirectory = Path("C:/WorkingDirectory/my-package/");
			arguments.WarnLeftBehind = warnLeftBehind;

			auto userDataPath = Build::Constants::GetSoupUserDataPath();
			auto recipeCache = RecipeCache();
			auto packageProvider = Build::LoadBuildGraph(
				arguments.WorkingDirectory,
				std::nullopt,
				arguments.GlobalParameters,
				userDataPath,
				arguments.HostPlatform,
				recipeCache);

			auto isSuccess = true;
			try {
				Build::Execute(packageProvider, arguments, userDataPath, {}, recipeCache);
			} catch (const BuildFailedException &) {
				isSuccess = false;
			}

			auto messages = testListener->GetMessages();
			auto report =
				std::string(warnLeftBehind ? "WARN" : "ERRO") +
				": 1>Operation \"Generate Core: [Wren]my-package\" left a process running "
				"that is not approved and was ended: helper.exe (100)";
			Assert::IsTrue(
				std::find(messages.begin(), messages.end(), report) != messages.end(),
				"Verify the process is reported");

			return isSuccess;
		}

		std::string_view GetRuntimeLibraryPath() {
#ifdef _WIN32
			return "C:/testlocation/";
#elif defined(__linux__)
			return "C:/lib/soup/";
#else
#error "Unknown platform"
#endif
		}

		std::string_view GetGenerateExePath() {
#ifdef _WIN32
			return "C:/testlocation/soup-generate.exe";
#elif defined(__linux__)
			return "C:/lib/soup/generate";
#else
#error "Unknown platform"
#endif
		}
	};
}
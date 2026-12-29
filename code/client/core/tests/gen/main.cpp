#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Core.Tests;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;

int main() {
	std::cout << "Running Tests..." << std::endl;

	TestState state = {0, 0};

	state += RunBuildTests();
	state += RunBuildEvaluateEngineTests();
	state += RunBuildHistoryCheckerTests();
	state += RunBuildObservedStateCheckerTests();
	state += RunBuildLoadEngineTests();
	state += RunBuildRunnerTests();
	state += RunFileSystemStateTests();
	state += RunPackageProviderTests();
	state += RunRecipeBuildLocationManagerTests();
	state += RunSystemAccessTrackerTests();

	state += RunLocalUserConfigExtensionsTests();
	state += RunLocalUserConfigTests();

	state += RunOperationGraphTests();
	state += RunOperationGraphManagerTests();
	state += RunOperationGraphReaderTests();
	state += RunOperationGraphWriterTests();
	state += RunOperationResultsTests();
	state += RunOperationResultsManagerTests();
	state += RunOperationResultsReaderTests();
	state += RunOperationResultsWriterTests();

	state += RunPackageManagerTests();

	state += RunPackageIdentifierTests();
	state += RunPackageNameTests();
	state += RunPackageReferenceTests();
	state += RunRecipeExtensionsTests();
	state += RunRecipeTests();
	state += RunRecipeSMLTests();

	state += RunValueTableManagerTests();
	state += RunValueTableReaderTests();
	state += RunValueTableWriterTests();

	std::cout << state.PassCount << " PASSED." << std::endl;
	std::cout << state.FailCount << " FAILED." << std::endl;

	if (state.FailCount > 0)
		return 1;
	else
		return 0;
}
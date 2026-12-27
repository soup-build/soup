module;

#include <filesystem>
#include <iostream>
#include <sstream>
#include <unordered_set>
#include <vector>

export module PrintGraph;

import Opal;
import Soup.Core;

namespace PrintGraph {
	std::string ToString(const std::vector<std::string> &valueList) {
		auto builder = std::stringstream();
		builder << "[";
		bool isFirst = true;
		for (auto value : valueList) {
			if (!isFirst) {
				builder << ", ";
			}

			builder << value;
			isFirst = false;
		}

		builder << "]";
		return builder.str();
	}

	std::string ToString(const std::vector<uint32_t> &valueList) {
		auto builder = std::stringstream();
		builder << "[";
		bool isFirst = true;
		for (auto value : valueList) {
			if (!isFirst) {
				builder << ", ";
			}

			builder << value;
			isFirst = false;
		}

		builder << "]";
		return builder.str();
	}

	std::string ToString(const std::vector<Soup::Core::ApprovedProcess> &valueList) {
		auto builder = std::stringstream();
		builder << "[";
		bool isFirst = true;
		for (auto &value : valueList) {
			if (!isFirst) {
				builder << ", ";
			}

			builder << value.Name << ": " << value.Reason;
			isFirst = false;
		}

		builder << "]";
		return builder.str();
	}

	void PrintFiles(const Soup::Core::FileSystemState &fileSystemState) {
		for (const auto &[key, value] : fileSystemState.GetFiles()) {
			std::cout << "File: " << key << " " << value.ToString() << std::endl;
		}
	}

	void PrintOperations(Soup::Core::OperationGraph &graph) {
		for (auto operation : graph.GetOperations()) {
			const auto &operationInfo = operation.second;
			std::cout << "Operation: " << operationInfo.Id << std::endl;
			std::cout << "  Title: " << operationInfo.Title << std::endl;
			std::cout << "  Command-WorkingDirectory: "
					  << operationInfo.Command.WorkingDirectory.ToString() << std::endl;
			std::cout << "  Command-Executable: " << operationInfo.Command.Executable.ToString()
					  << std::endl;
			std::cout << "  Command-Arguments: " << ToString(operationInfo.Command.Arguments)
					  << std::endl;
			std::cout << "  DeclaredInput: " << ToString(operationInfo.DeclaredInput) << std::endl;
			std::cout << "  DeclaredOutput: " << ToString(operationInfo.DeclaredOutput)
					  << std::endl;
			std::cout << "  ReadAccess: " << ToString(operationInfo.ReadAccess) << std::endl;
			std::cout << "  WriteAccess: " << ToString(operationInfo.WriteAccess) << std::endl;
			std::cout << "  Children: " << ToString(operationInfo.Children) << std::endl;
			std::cout << "  DependencyCount: " << operationInfo.DependencyCount << std::endl;
			std::cout << "  ApprovedProcesses: " << ToString(operationInfo.ApprovedProcesses)
					  << std::endl;
		}
	}

	void PrintGraph(
		const std::string &indent,
		const std::vector<Soup::Core::OperationId> &operationIds,
		Soup::Core::OperationGraph &graph,
		const std::unordered_set<Soup::Core::OperationId> &parentOperationSet) {
		auto childIndent = indent + "  ";
		for (auto operationId : operationIds) {
			const auto &operationInfo = graph.GetOperationInfo(operationId);
			if (parentOperationSet.find(operationId) != parentOperationSet.end()) {
				std::cerr << indent << "ERROR: CIRCULAR DEPENDENCIES -" << operationInfo.Title
						  << std::endl;
			} else {
				std::cout << indent << operationInfo.Title << std::endl;
				auto updatedParentSet =
					std::unordered_set<Soup::Core::OperationId>(parentOperationSet);
				updatedParentSet.insert(operationId);
				PrintGraph(childIndent, operationInfo.Children, graph, updatedParentSet);
			}
		}
	}

	void PrintGraph(Soup::Core::OperationGraph &graph) {
		std::cout << "Graph:" << std::endl;
		auto emptySet = std::unordered_set<Soup::Core::OperationId>();
		PrintGraph("", graph.GetRootOperationIds(), graph, emptySet);
	}

	export void LoadAndPrintGenerateResult(const Opal::Path &generateResultFile) {
		if (!Opal::System::IFileSystem::Current().Exists(generateResultFile)) {
			throw std::runtime_error("Generate result file does not exist");
		}

		// Open the file to read from
		auto file = Opal::System::IFileSystem::Current().OpenRead(generateResultFile, true);

		// Read the contents of the build state file
		auto fileSystemState = Soup::Core::FileSystemState();
		auto generateResult =
			Soup::Core::GenerateResultReader::Deserialize(file->GetInStream(), fileSystemState);

		PrintFiles(fileSystemState);
		PrintOperations(generateResult.GetGraph());
		PrintGraph(generateResult.GetGraph());

		std::cout << "HasPreprocessor: " << Soup::Core::FormatUtils::FormatBool(generateResult.HasPreprocessor())
				  << std::endl;
	}

	export void LoadAndPrintOperationGraph(const Opal::Path &operationGraphFile) {
		if (!Opal::System::IFileSystem::Current().Exists(operationGraphFile)) {
			throw std::runtime_error("Operation graph file does not exist");
		}

		// Open the file to read from
		auto file = Opal::System::IFileSystem::Current().OpenRead(operationGraphFile, true);

		// Read the contents of the build state file
		auto fileSystemState = Soup::Core::FileSystemState();
		auto graph =
			Soup::Core::OperationGraphReader::Deserialize(file->GetInStream(), fileSystemState);

		PrintFiles(fileSystemState);
		PrintOperations(graph);
		PrintGraph(graph);
	}
}
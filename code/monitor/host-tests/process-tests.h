// <copyright file="process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// What a monitored process has to do on every platform: run the program, hand
	/// back its result and report the files it touched.
	/// </summary>
	class ProcessTests {
	public:
		ProcessTests(const TestContext &context) : m_context(context) {
		}

		// [[Fact]]
		void ExitCode_Zero() {
			auto result = m_context.Run({"exit", "0"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void ExitCode_NonZero() {
			auto result = m_context.Run({"exit", "3"});

			Assert::AreEqual(3, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void Output_Captured() {
			auto result = m_context.Run({"print", "to-out", "to-error"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::AreEqual(std::string("to-out"), result.StandardOutput, "Verify stdout");
			Assert::AreEqual(std::string("to-error"), result.StandardError, "Verify stderr");
		}

		// [[Fact]]
		void Output_LargerThanPipe() {
			// A program that writes more than a pipe holds must not stall
			auto result = m_context.Run({"flood", "512"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::AreEqual(
				(size_t)512 * 1024, result.StandardOutput.size(), "Verify all of stdout is read");
			Assert::AreEqual(
				(size_t)512 * 1024, result.StandardError.size(), "Verify all of stderr is read");
		}

		// [[Fact]]
		void Read_ExistingFile() {
			m_context.WriteFile("read-existing.txt");
			auto file = m_context.GetFile("read-existing.txt");

			auto result = m_context.Run({"read", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.HasEvent(std::format("read: {} exists", file)), "Verify read is reported");
		}

		// [[Fact]]
		void Read_MissingFile() {
			auto file = m_context.GetFile("read-missing.txt");

			auto result = m_context.Run({"read", file});

			Assert::AreEqual(1, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.HasEvent(std::format("read: {} missing", file)),
				"Verify failed read is reported");
		}

		// [[Fact]]
		void Write_File() {
			auto file = m_context.GetFile("write.txt");

			auto result = m_context.Run({"write", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(m_context.Exists("write.txt"), "Verify file is written");
			Assert::IsTrue(
				result.HasEvent(std::format("write: {}", file)), "Verify write is reported");
		}

		// [[Fact]]
		void Delete_File() {
			m_context.WriteFile("delete.txt");
			auto file = m_context.GetFile("delete.txt");

			auto result = m_context.Run({"delete", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsFalse(m_context.Exists("delete.txt"), "Verify file is deleted");
			Assert::IsTrue(
				result.HasEvent(std::format("delete: {}", file)), "Verify delete is reported");
		}

		// [[Fact]]
		void ChildProcess_WriteIsReported() {
			auto file = m_context.GetFile("child-write.txt");

			auto result = m_context.Run({"spawn", "write", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(m_context.Exists("child-write.txt"), "Verify file is written");
			Assert::IsTrue(
				result.HasEvent(std::format("write: {}", file)),
				"Verify write of the child is reported");
		}

		// [[Fact]]
		void ChildProcess_ExitCodeIsOfMainProcess() {
			auto result = m_context.Run({"spawn", "exit", "5"});

			Assert::AreEqual(5, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void Sequential_NothingCarriesOver() {
			auto first = m_context.GetFile("sequential-first.txt");
			auto second = m_context.GetFile("sequential-second.txt");

			auto firstResult = m_context.Run({"write", first});
			auto secondResult = m_context.Run({"write", second});

			Assert::IsTrue(firstResult.HasEvent(std::format("write: {}", first)), "Verify first");
			Assert::IsTrue(secondResult.HasEvent(std::format("write: {}", second)), "Verify second");
			Assert::IsFalse(
				secondResult.HasEventContaining("sequential-first.txt"),
				"Verify the first operation is not reported for the second");
		}

	private:
		const TestContext &m_context;
	};

	TestState RunProcessTests(const TestContext &context) {
		auto className = "ProcessTests";
		auto testClass = std::make_shared<ProcessTests>(context);
		TestState state = {0, 0};
		state += RunTest(className, "ExitCode_Zero", [&]() { testClass->ExitCode_Zero(); });
		state += RunTest(className, "ExitCode_NonZero", [&]() { testClass->ExitCode_NonZero(); });
		state += RunTest(className, "Output_Captured", [&]() { testClass->Output_Captured(); });
		state += RunTest(
			className, "Output_LargerThanPipe", [&]() { testClass->Output_LargerThanPipe(); });
		state += RunTest(className, "Read_ExistingFile", [&]() { testClass->Read_ExistingFile(); });
		state += RunTest(className, "Read_MissingFile", [&]() { testClass->Read_MissingFile(); });
		state += RunTest(className, "Write_File", [&]() { testClass->Write_File(); });
		state += RunTest(className, "Delete_File", [&]() { testClass->Delete_File(); });
		state += RunTest(className, "ChildProcess_WriteIsReported", [&]() {
			testClass->ChildProcess_WriteIsReported();
		});
		state += RunTest(className, "ChildProcess_ExitCodeIsOfMainProcess", [&]() {
			testClass->ChildProcess_ExitCodeIsOfMainProcess();
		});
		state += RunTest(className, "Sequential_NothingCarriesOver", [&]() {
			testClass->Sequential_NothingCarriesOver();
		});
		return state;
	}
}

// <copyright file="operation-graph-round-trip-unittests.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

using Opal;
using Opal.System;
using System;
using System.Linq;
using System.Text;
using Xunit;
using Path = Opal.Path;

namespace Soup.Build.Utilities.UnitTests;

[Collection("Opal")]
public sealed class OperationGraphRoundTripUnitTests : IDisposable
{
	private readonly string directory =
		System.IO.Directory.CreateTempSubdirectory("soup-operation-graph-").FullName;

	public void Dispose()
	{
		System.IO.Directory.Delete(this.directory, true);
	}

	[Fact]
	public void OperationGraph_ApprovedProcesses()
	{
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(new RuntimeFileSystem());
		var fileSystemState = new FileSystemState();
		var expected = CreateOperation(fileSystemState);
		var file = new Path($"{this.directory.Replace('\\', '/')}/graph.bog");

		OperationGraphManager.SaveState(
			file, new OperationGraph([], [expected.Id], [expected]), fileSystemState);
		var isLoaded = OperationGraphManager.TryLoadState(file, fileSystemState, out var actual);

		Assert.True(isLoaded);
		VerifyOperation(expected, actual!);
		VerifyPathFormat(file);
	}

	[Theory]
	[InlineData(false)]
	[InlineData(true)]
	public void GenerateResult_ApprovedProcesses(bool isPreprocessor)
	{
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(new RuntimeFileSystem());
		var fileSystemState = new FileSystemState();
		var expected = CreateOperation(fileSystemState);
		var file = new Path($"{this.directory.Replace('\\', '/')}/result.bgr");

		GenerateResultManager.SaveState(
			file,
			new GenerateResult(new OperationGraph([], [expected.Id], [expected]), isPreprocessor),
			fileSystemState);
		var isLoaded = GenerateResultManager.TryLoadState(file, fileSystemState, out var actual);

		Assert.True(isLoaded);
		Assert.Equal(isPreprocessor, actual!.IsPreprocessor);
		VerifyOperation(expected, actual.EvaluateGraph);
		VerifyPathFormat(file);
	}

	[Fact]
	public void OperationResults_LeftBehindProcesses()
	{
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(new RuntimeFileSystem());
		var file = new Path($"{this.directory.Replace('\\', '/')}/results.bor");

		// Only the client writes this file
		using (var writer = new System.IO.BinaryWriter(System.IO.File.Create(file.ToString())))
		{
			writer.Write("BOR\0"u8);
			writer.Write(5u);
			writer.Write("FIS\0"u8);
			writer.Write(0u);
			writer.Write("RTS\0"u8);
			writer.Write(2u);

			// One that left a process that could not be identified and one with more bytes than
			// characters in its name
			WriteResult(writer, 5);
			writer.Write(1u);
			writer.Write(2u);
			writer.Write(0u);
			var name = Encoding.UTF8.GetBytes("hjälper.exe");
			writer.Write((uint)name.Length);
			writer.Write(name);

			// One that was not monitored
			WriteResult(writer, 6);
			writer.Write(0u);
		}

		var isLoaded = OperationResultsManager.TryLoadState(file, new FileSystemState(), out var actual);

		Assert.True(isLoaded);
		Assert.Equal(["", "hjälper.exe"], actual!.Results[new OperationId(5)].LeftBehindProcesses!);
		Assert.Null(actual.Results[new OperationId(6)].LeftBehindProcesses);
	}

	[Fact]
	public void OperationResults_TruncatedName_IsNotLoaded()
	{
		using var scopedTraceListener = new ScopedTraceListenerRegister(new TestTraceListener());
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(new RuntimeFileSystem());
		var file = new Path($"{this.directory.Replace('\\', '/')}/truncated.bor");

		using (var writer = new System.IO.BinaryWriter(System.IO.File.Create(file.ToString())))
		{
			writer.Write("BOR\0"u8);
			writer.Write(5u);
			writer.Write("FIS\0"u8);
			writer.Write(0u);
			writer.Write("RTS\0"u8);
			writer.Write(1u);
			WriteResult(writer, 5);
			writer.Write(1u);
			writer.Write(1u);
			writer.Write((uint)"vctip.exe"u8.Length);
			writer.Write("vctip"u8);
		}

		Assert.False(OperationResultsManager.TryLoadState(file, new FileSystemState(), out _));
	}

	private static void WriteResult(System.IO.BinaryWriter writer, uint operationId)
	{
		writer.Write(operationId);

		// Successful, the evaluate time, no input, no output and no values
		writer.Write(1u);
		writer.Write(0L);
		writer.Write(0u);
		writer.Write(0u);
		writer.Write(0u);
	}

	/// <summary>
	/// The client writes the size of a path in bytes. A reader and a writer that both use
	/// characters agree with each other but not with it.
	/// </summary>
	private static void VerifyPathFormat(Path file)
	{
		var path = Encoding.UTF8.GetBytes("C:/Root/hjälper.txt");
		var expected = BitConverter.GetBytes((uint)path.Length).Concat(path).ToArray();
		var content = System.IO.File.ReadAllBytes(file.ToString());
		Assert.True(content.AsSpan().IndexOf(expected) >= 0);
	}

	private static void VerifyOperation(OperationInfo expected, OperationGraph graph)
	{
		Assert.Equal(
			["C:/Root/Input.txt", "C:/Root/Output.txt", "C:/Root/hjälper.txt"],
			graph.ReferencedFiles.Select(file => file.Path.ToString())
				.Order(StringComparer.Ordinal));

		var actual = graph.Operations.Values.Single();
		Assert.Equal(expected.Title, actual.Title);
		Assert.Equal(expected.Command.Arguments, actual.Command.Arguments);
		Assert.Equal(expected.DeclaredInput, actual.DeclaredInput);
		Assert.Equal(expected.DeclaredOutput, actual.DeclaredOutput);
		Assert.Equal(expected.DependencyCount, actual.DependencyCount);
		Assert.Equal(expected.ApprovedProcesses, actual.ApprovedProcesses);
	}

	private static OperationInfo CreateOperation(FileSystemState fileSystemState)
	{
		return new OperationInfo(
			new OperationId(5),
			"TestOperation",
			new CommandInfo(new Path("C:/Root/"), new Path("./DoStuff.exe"), ["arg1", "arg2"]),
			[
				fileSystemState.ToFileId(new Path("C:/Root/Input.txt")),

				// More bytes than characters
				fileSystemState.ToFileId(new Path("C:/Root/hjälper.txt")),
			],
			[fileSystemState.ToFileId(new Path("C:/Root/Output.txt"))],
			[],
			[],
			[],
			1,
			[
				new ApprovedProcess("helper.exe", "Reports usage"),

				// More bytes than characters
				new ApprovedProcess("hjälper.exe", "Skriver symboler – går inte att stänga av"),
			]);
	}
}

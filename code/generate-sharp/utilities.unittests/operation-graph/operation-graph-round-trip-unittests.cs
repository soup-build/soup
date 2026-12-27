// <copyright file="operation-graph-round-trip-unittests.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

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

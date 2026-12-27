// <copyright file="generate-result-writer.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Soup.Build.Utilities;

/// <summary>
/// The generate result state writer
/// </summary>
internal static class GenerateResultWriter
{
	// Binary Generate Result file format
	private static uint FileVersion => 2;

	internal static readonly char[] FIS = ['F', 'I', 'S', '\0'];
	internal static readonly char[] BGR = ['B', 'G', 'R', '\0'];
	internal static readonly char[] ROP = ['R', 'O', 'P', '\0'];
	internal static readonly char[] OPS = ['O', 'P', 'S', '\0'];

	public static void Serialize(GenerateResult state, BinaryWriter writer)
	{
		// Write the File Header with version
		writer.Write(BGR);
		writer.Write(FileVersion);

		writer.Write(state.IsPreprocessor ? 1u : 0u);

		// Write out the set of files
		var files = state.EvaluateGraph.ReferencedFiles;
		writer.Write(FIS);
		writer.Write((uint)files.Count);
		foreach (var file in files)
		{
			// Write the file id + path length + path
			writer.Write(file.FileId.Value);
			WriteValue(writer, file.Path.ToString());
		}

		// Write out the root operation ids
		writer.Write(ROP);
		WriteValues(writer, state.EvaluateGraph.RootOperationIds);

		// Write out the set of operations
		writer.Write(OPS);
		writer.Write((uint)state.EvaluateGraph.Operations.Count);
		foreach (var operationValue in state.EvaluateGraph.Operations)
		{
			OperationGraphWriter.WriteOperationInfo(writer, operationValue.Value);
		}
	}

	private static void WriteValue(BinaryWriter writer, string value)
	{
		// The size is in bytes, not in characters
		var bytes = Encoding.UTF8.GetBytes(value);
		writer.Write((uint)bytes.Length);
		writer.Write(bytes);
	}

	private static void WriteValues(BinaryWriter writer, IList<OperationId> values)
	{
		writer.Write((uint)values.Count);
		foreach (var value in values)
		{
			writer.Write(value.Value);
		}
	}
}
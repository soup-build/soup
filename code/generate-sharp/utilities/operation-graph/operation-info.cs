// <copyright file="operation-info.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

using System;
using System.Collections.Generic;
using System.Linq;

namespace Soup.Build.Utilities;

public record OperationId(uint Value);

/// <summary>
/// A process the operation is known to leave running, by the file name of its executable, and
/// the reason it has to exist
/// </summary>
public record ApprovedProcess(string Name, string Reason);

public class OperationInfo : IEquatable<OperationInfo>
{
	/// <summary>
	/// Initializes a new instance of the <see cref="OperationInfo"/> class.
	/// </summary>
	public OperationInfo() :
		this(
			new OperationId(0),
			string.Empty,
			new CommandInfo(),
			[],
			[],
			[],
			[],
			[],
			0,
			[])
	{
	}

	/// <summary>
	/// Initializes a new instance of the <see cref="OperationInfo"/> class.
	/// </summary>
	public OperationInfo(
		OperationId id,
		string title,
		CommandInfo command,
		IList<FileId> declaredInput,
		IList<FileId> declaredOutput,
		IList<FileId> readAccess,
		IList<FileId> writeAccess) :
		this(
			id,
			title,
			command,
			declaredInput,
			declaredOutput,
			readAccess,
			writeAccess,
			[],
			0,
			[])
	{
	}

	/// <summary>
	/// Initializes a new instance of the <see cref="OperationInfo"/> class.
	/// </summary>
	public OperationInfo(
		OperationId id,
		string title,
		CommandInfo command,
		IList<FileId> declaredInput,
		IList<FileId> declaredOutput,
		IList<FileId> readAccess,
		IList<FileId> writeAccess,
		IList<OperationId> children,
		uint dependencyCount,
		IList<ApprovedProcess> approvedProcesses)
	{
		this.Id = id;
		this.Title = title;
		this.Command = command;
		this.DeclaredInput = declaredInput;
		this.DeclaredOutput = declaredOutput;
		this.ReadAccess = readAccess;
		this.WriteAccess = writeAccess;
		this.Children = children;
		this.DependencyCount = dependencyCount;
		this.ApprovedProcesses = approvedProcesses;
	}

	public bool Equals(OperationInfo? other)
	{
		if (other is null)
			return false;

		var result = this.Id == other.Id &&
			this.Title == other.Title &&
			this.Command == other.Command &&
			Enumerable.SequenceEqual(this.DeclaredInput, other.DeclaredInput) &&
			Enumerable.SequenceEqual(this.DeclaredOutput, other.DeclaredOutput) &&
			Enumerable.SequenceEqual(this.ReadAccess, other.ReadAccess) &&
			Enumerable.SequenceEqual(this.WriteAccess, other.WriteAccess) &&
			Enumerable.SequenceEqual(this.Children, other.Children) &&
			this.DependencyCount == other.DependencyCount &&
			Enumerable.SequenceEqual(this.ApprovedProcesses, other.ApprovedProcesses);

		return result;
	}

	public override bool Equals(object? obj)
	{
		return Equals(obj as OperationInfo);
	}

	public override int GetHashCode()
	{
		return (this.Id.GetHashCode() * 0x100000) + (this.Title.GetHashCode(StringComparison.InvariantCulture) * 0x1000) + this.Command.GetHashCode();
	}

	public static bool operator ==(OperationInfo lhs, OperationInfo other)
	{
		if (lhs is null)
			return other is null;
		return lhs.Equals(other);
	}

	public static bool operator !=(OperationInfo lhs, OperationInfo other)
	{
		return !(lhs == other);
	}

	public OperationId Id { get; init; }
	public string Title { get; init; }
	public CommandInfo Command { get; init; }
	public IList<FileId> DeclaredInput { get; init; }
	public IList<FileId> DeclaredOutput { get; init; }
	public IList<FileId> ReadAccess { get; init; }
	public IList<FileId> WriteAccess { get; init; }
	public IList<OperationId> Children { get; init; }
	public uint DependencyCount { get; set; }
	public IList<ApprovedProcess> ApprovedProcesses { get; init; }
}
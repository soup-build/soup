// <copyright file="operation-result.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

using System;
using System.Collections.Generic;
using System.Linq;

namespace Soup.Build.Utilities;

public class OperationResult : IEquatable<OperationResult>
{
	/// <summary>
	/// Initializes a new instance of the <see cref="OperationResult"/> class.
	/// </summary>
	public OperationResult(
		bool wasSuccessfulRun,
		DateTime evaluateTime,
		IList<FileId> observedInput,
		IList<FileId> observedOutput,
		ValueTable? observedValues,
		IList<string>? leftBehindProcesses)
	{
		this.WasSuccessfulRun = wasSuccessfulRun;
		this.EvaluateTime = evaluateTime;
		this.ObservedInput = observedInput;
		this.ObservedOutput = observedOutput;
		this.ObservedValues = observedValues;
		this.LeftBehindProcesses = leftBehindProcesses;
	}

	public bool Equals(OperationResult? other)
	{
		if (other is null)
			return false;

		var result = this.WasSuccessfulRun == other.WasSuccessfulRun &&
			this.EvaluateTime == other.EvaluateTime &&
			Enumerable.SequenceEqual(this.ObservedInput, other.ObservedInput) &&
			Enumerable.SequenceEqual(this.ObservedOutput, other.ObservedOutput) &&
			(this.LeftBehindProcesses is null) == (other.LeftBehindProcesses is null) &&
			Enumerable.SequenceEqual(this.LeftBehindProcesses ?? [], other.LeftBehindProcesses ?? []);

		return result;
	}

	public override bool Equals(object? obj)
	{
		return Equals(obj as OperationResult);
	}

	public override int GetHashCode()
	{
		return (this.WasSuccessfulRun.GetHashCode() * 0x100000) + (this.EvaluateTime.GetHashCode() * 0x1000);
	}

	public static bool operator ==(OperationResult? lhs, OperationResult? rhs)
	{
		if (lhs is null)
			return rhs is null;
		return lhs.Equals(rhs);
	}

	public static bool operator !=(OperationResult? lhs, OperationResult? rhs)
	{
		return !(lhs == rhs);
	}

	public bool WasSuccessfulRun { get; init; }
	public DateTime EvaluateTime { get; init; }
	public IList<FileId> ObservedInput { get; init; }
	public IList<FileId> ObservedOutput { get; init; }
	public ValueTable? ObservedValues { get; init; }

	/// <summary>
	/// Gets the executable names of the processes the operation left running. The name is empty for
	/// a process that could not be identified. Null when the operation ran without the monitor.
	/// </summary>
	public IList<string>? LeftBehindProcesses { get; init; }
}
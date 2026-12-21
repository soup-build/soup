// <copyright file="go-sdk-utilities.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

using Opal;
using Opal.System;
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using Path = Opal.Path;

namespace Soup.Build.Discover;

public static partial class GoSDKUtilities
{
	public static async Task<(
		string Version,
		Path GoRoot,
		Path GoExecutable,
		Path ToolDirectory,
		Path ModCache,
		string OS,
		string Arch,
		IList<Path> SourceDirectories)?> TryFindGoAsync(OSPlatform platform)
	{
		var goExecutablePath = await TryFindGoExecutableAsync(platform);
		if (goExecutablePath is null)
		{
			Log.HighPriority("Could not find go");
			return null;
		}

		Log.HighPriority($"Using Go: {goExecutablePath}");

		// Ask the toolchain itself where it lives and what it targets
		var environment = await TryLoadGoEnvironmentAsync(platform, goExecutablePath);
		if (environment is null)
		{
			Log.Warning("Failed to load the Go environment");
			return null;
		}

		if (!TryGetRequiredValue(environment, "GOROOT", out var goRootValue) ||
			!TryGetRequiredValue(environment, "GOVERSION", out var goVersionValue) ||
			!TryGetRequiredValue(environment, "GOMODCACHE", out var goModCacheValue) ||
			!TryGetRequiredValue(environment, "GOHOSTOS", out var goHostOS) ||
			!TryGetRequiredValue(environment, "GOHOSTARCH", out var goHostArch))
		{
			return null;
		}

		var goRoot = ParseDirectory(goRootValue);
		var modCache = ParseDirectory(goModCacheValue);
		var toolDirectory = goRoot + new Path($"./pkg/tool/{goHostOS}_{goHostArch}/");

		// The version is the toolchain name without the go prefix
		var version = goVersionValue.StartsWith("go", StringComparison.Ordinal) ?
			goVersionValue[2..] :
			goVersionValue;

		// Prefer the real executable inside the root over a link that was found on the path
		var rootExecutablePath = goRoot + GetGoExecutableRelativePath(platform);
		if (LifetimeManager.Get<IFileSystem>().Exists(rootExecutablePath))
			goExecutablePath = rootExecutablePath;

		// Grant access to the install folder and the module cache
		var sourceDirectories = new List<Path>()
		{
			goRoot,
			modCache,
		};

		Log.Info($"Found Go: {version} {goRoot}");
		return (
			version,
			goRoot,
			goExecutablePath,
			toolDirectory,
			modCache,
			goHostOS,
			goHostArch,
			sourceDirectories);
	}

	private static async Task<Path?> TryFindGoExecutableAsync(OSPlatform platform)
	{
		// Check the path first
		var goExecutablePath = await WhereIsUtilities.TryFindExecutableAsync(platform, "go");
		if (goExecutablePath is not null)
			return goExecutablePath;

		// Fall back to the newest toolchain installed under the user sdk folder
		var sdkDirectory = LifetimeManager.Get<IFileSystem>().GetUserProfileDirectory() +
			new Path("./sdk/");
		Log.Info($"Check Go SDK Directory: {sdkDirectory}");
		if (!LifetimeManager.Get<IFileSystem>().Exists(sdkDirectory))
			return null;

		var nameRegex = ParseGoToolchainNameRegex();
		Path? newestExecutablePath = null;
		(int Major, int Minor, int Patch, int Release, int PreRelease)? newestVersion = null;
		foreach (var child in LifetimeManager.Get<IFileSystem>().GetChildDirectories(sdkDirectory))
		{
			var name = child.Path.DecomposeDirectories().Last();
			var matchName = nameRegex.Match(name);
			if (!matchName.Success)
				continue;

			var executablePath = child.Path + GetGoExecutableRelativePath(platform);
			if (!LifetimeManager.Get<IFileSystem>().Exists(executablePath))
				continue;

			// A release is always newer than the pre-releases that lead up to it
			var isRelease = !matchName.Groups["PreRelease"].Success;
			var version = (
				ParseVersionGroup(matchName.Groups["Major"]),
				ParseVersionGroup(matchName.Groups["Minor"]),
				ParseVersionGroup(matchName.Groups["Patch"]),
				isRelease ? 2 : (matchName.Groups["PreReleaseName"].Value == "rc" ? 1 : 0),
				ParseVersionGroup(matchName.Groups["PreReleaseVersion"]));

			Log.Info($"Found Go Toolchain: {child.Path}");
			if (newestVersion is null || version.CompareTo(newestVersion.Value) > 0)
			{
				newestVersion = version;
				newestExecutablePath = executablePath;
			}
		}

		return newestExecutablePath;
	}

	private static async Task<Dictionary<string, string>?> TryLoadGoEnvironmentAsync(
		OSPlatform platform,
		Path goExecutablePath)
	{
		// Force the local toolchain and clear the flags so a go.mod or go.work
		// in the current directory cannot switch toolchains
		var goCommand =
			$"\"{goExecutablePath}\" env -json GOROOT GOVERSION GOMODCACHE GOHOSTOS GOHOSTARCH";
		string executable;
		List<string> arguments;
		switch (platform)
		{
			case OSPlatform.Windows:
				executable = "C:/Windows/System32/cmd.exe";
				arguments =
				[
					"/C",
					$"\"set GOTOOLCHAIN=local&& set GOFLAGS=&& {goCommand}\"",
				];
				break;
			case OSPlatform.Linux:
				executable = "env";
				arguments =
				[
					"GOTOOLCHAIN=local",
					"GOFLAGS=",
					goCommand,
				];
				break;
			default:
				throw new InvalidOperationException("Unsupported operating system");
		}

		var stdOut = await ExecutableUtilities.RunExecutableAsync(executable, arguments);
		if (string.IsNullOrWhiteSpace(stdOut))
			return null;

		try
		{
			using var document = JsonDocument.Parse(stdOut);
			if (document.RootElement.ValueKind != JsonValueKind.Object)
			{
				Log.Warning("Go environment format invalid");
				return null;
			}

			var result = new Dictionary<string, string>();
			foreach (var property in document.RootElement.EnumerateObject())
			{
				if (property.Value.ValueKind == JsonValueKind.String)
					result[property.Name] = property.Value.GetString() ?? string.Empty;
			}

			return result;
		}
		catch (JsonException)
		{
			Log.Warning("Go environment format invalid");
			return null;
		}
	}

	private static bool TryGetRequiredValue(
		Dictionary<string, string> environment,
		string name,
		out string value)
	{
		if (environment.TryGetValue(name, out var result) && !string.IsNullOrEmpty(result))
		{
			value = result;
			return true;
		}
		else
		{
			Log.Warning($"Go environment missing value: {name}");
			value = string.Empty;
			return false;
		}
	}

	private static Path GetGoExecutableRelativePath(OSPlatform platform)
	{
		return platform switch
		{
			OSPlatform.Windows => new Path("./bin/go.exe"),
			OSPlatform.Linux => new Path("./bin/go"),
			_ => throw new InvalidOperationException("Unsupported operating system"),
		};
	}

	private static Path ParseDirectory(string value)
	{
		// Directories always end with a trailing separator
		if (value.EndsWith('/') || value.EndsWith('\\'))
			return Path.Parse(value);
		else
			return Path.Parse($"{value}/");
	}

	private static int ParseVersionGroup(Group group)
	{
		return group.Success ? int.Parse(group.Value, CultureInfo.InvariantCulture) : 0;
	}

	[GeneratedRegex(@"^go(?<Major>\d+)(\.(?<Minor>\d+))?(\.(?<Patch>\d+))?(?<PreRelease>(?<PreReleaseName>rc|beta)(?<PreReleaseVersion>\d+))?$")]
	private static partial Regex ParseGoToolchainNameRegex();
}

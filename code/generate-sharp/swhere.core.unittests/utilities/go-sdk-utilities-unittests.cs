// <copyright file="go-sdk-utilities-unittests.cs" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

using Opal;
using Opal.System;
using System.Threading.Tasks;
using Xunit;
using Path = Opal.Path;

namespace Soup.Build.Discover.UnitTests;

[Collection("Opal")]
public class GoSDKUtilitiesUnitTests
{
	[Fact]
	public async Task TryFindGoAsync_Windows_OnPath()
	{
		// Register the test listener
		var testListener = new TestTraceListener();
		using var scopedTraceListener = new ScopedTraceListenerRegister(testListener);

		var mockProcessManager = new MockProcessManager();
		using var scopedProcessManager = new ScopedSingleton<IProcessManager>(mockProcessManager);

		var mockFileSystem = new MockFileSystem();
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(mockFileSystem);

		mockProcessManager.RegisterExecuteResult(
			"CreateProcess: 1 [./] C:/Windows/System32/where.exe go",
			"C:\\Program Files\\Go\\bin\\go.exe\r\n");
		mockProcessManager.RegisterExecuteResult(
			"CreateProcess: 2 [./] C:/Windows/System32/cmd.exe /C \"set GOTOOLCHAIN=local&& set GOFLAGS=&& \"C:/Program Files/Go/bin/go.exe\" env -json GOROOT GOVERSION GOMODCACHE GOHOSTOS GOHOSTARCH\"",
			"{\n\t\"GOHOSTARCH\": \"amd64\",\n\t\"GOHOSTOS\": \"windows\",\n\t\"GOMODCACHE\": \"C:\\\\Users\\\\Me\\\\go\\\\pkg\\\\mod\",\n\t\"GOROOT\": \"C:\\\\Program Files\\\\Go\",\n\t\"GOVERSION\": \"go1.27.5\"\n}\n");

		mockFileSystem.CreateMockFile(
			new Path("C:/Program Files/Go/bin/go.exe"),
			new MockFile(new System.IO.MemoryStream()));

		var result = await GoSDKUtilities.TryFindGoAsync(OSPlatform.Windows);

		var value = Assert.NotNull(result);
		Assert.Equal("1.27.5", value.Version);
		Assert.Equal(new Path("C:/Program Files/Go/"), value.GoRoot);
		Assert.Equal(new Path("C:/Program Files/Go/bin/go.exe"), value.GoExecutable);
		Assert.Equal(
			new Path("C:/Program Files/Go/pkg/tool/windows_amd64/"),
			value.ToolDirectory);
		Assert.Equal(new Path("C:/Users/Me/go/pkg/mod/"), value.ModCache);
		Assert.Equal("windows", value.OS);
		Assert.Equal("amd64", value.Arch);
		Assert.Equal(
			[
				new Path("C:/Program Files/Go/"),
				new Path("C:/Users/Me/go/pkg/mod/"),
			],
			value.SourceDirectories);

		// Verify expected logs
		Assert.Equal(
			[
				"INFO: C:/Windows/System32/where.exe go",
				"HIGH: Using Go: C:/Program Files/Go/bin/go.exe",
				"INFO: C:/Windows/System32/cmd.exe /C \"set GOTOOLCHAIN=local&& set GOFLAGS=&& \"C:/Program Files/Go/bin/go.exe\" env -json GOROOT GOVERSION GOMODCACHE GOHOSTOS GOHOSTARCH\"",
				"INFO: Found Go: 1.27.5 C:/Program Files/Go/",
			],
			testListener.Messages);

		// Verify expected file system requests
		Assert.Equal(
			[
				"Exists: C:/Program Files/Go/bin/go.exe",
			],
			mockFileSystem.Requests);

		// Verify expected process requests
		Assert.Equal(
			[
				"CreateProcess: 1 [./] C:/Windows/System32/where.exe go",
				"ProcessStart: 1",
				"WaitForExit: 1",
				"GetStandardOutput: 1",
				"GetStandardError: 1",
				"GetExitCode: 1",
				"CreateProcess: 2 [./] C:/Windows/System32/cmd.exe /C \"set GOTOOLCHAIN=local&& set GOFLAGS=&& \"C:/Program Files/Go/bin/go.exe\" env -json GOROOT GOVERSION GOMODCACHE GOHOSTOS GOHOSTARCH\"",
				"ProcessStart: 2",
				"WaitForExit: 2",
				"GetStandardOutput: 2",
				"GetStandardError: 2",
				"GetExitCode: 2",
			],
			mockProcessManager.Requests);
	}

	[Fact]
	public async Task TryFindGoAsync_Linux_UserSDKFallback_UsesNewest()
	{
		// Register the test listener
		var testListener = new TestTraceListener();
		using var scopedTraceListener = new ScopedTraceListenerRegister(testListener);

		var mockProcessManager = new MockProcessManager();
		using var scopedProcessManager = new ScopedSingleton<IProcessManager>(mockProcessManager);

		var mockFileSystem = new MockFileSystem();
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(mockFileSystem);

		// Not on the path
		mockProcessManager.RegisterExecuteResult(
			"CreateProcess: 2 [./] env GOTOOLCHAIN=local GOFLAGS= \"C:/Users/Me/sdk/go1.27.5/bin/go\" env -json GOROOT GOVERSION GOMODCACHE GOHOSTOS GOHOSTARCH",
			"{\n\t\"GOHOSTARCH\": \"amd64\",\n\t\"GOHOSTOS\": \"linux\",\n\t\"GOMODCACHE\": \"C:/Users/Me/go/pkg/mod\",\n\t\"GOROOT\": \"C:/Users/Me/sdk/go1.27.5\",\n\t\"GOVERSION\": \"go1.27.5\"\n}\n");

		mockFileSystem.RegisterChildren(
			new Path("C:/Users/Me/sdk/"),
			[
				new DirectoryEntry() { Path = new Path("C:/Users/Me/sdk/go1.9.7/"), IsDirectory = true, },
				new DirectoryEntry() { Path = new Path("C:/Users/Me/sdk/go1.27.5/"), IsDirectory = true, },
				new DirectoryEntry() { Path = new Path("C:/Users/Me/sdk/go1.27rc1/"), IsDirectory = true, },
				new DirectoryEntry() { Path = new Path("C:/Users/Me/sdk/go1.28.0/"), IsDirectory = true, },
				new DirectoryEntry() { Path = new Path("C:/Users/Me/sdk/gotip/"), IsDirectory = true, },
			]);
		mockFileSystem.CreateMockFile(
			new Path("C:/Users/Me/sdk/go1.9.7/bin/go"),
			new MockFile(new System.IO.MemoryStream()));
		mockFileSystem.CreateMockFile(
			new Path("C:/Users/Me/sdk/go1.27.5/bin/go"),
			new MockFile(new System.IO.MemoryStream()));
		mockFileSystem.CreateMockFile(
			new Path("C:/Users/Me/sdk/go1.27rc1/bin/go"),
			new MockFile(new System.IO.MemoryStream()));

		var result = await GoSDKUtilities.TryFindGoAsync(OSPlatform.Linux);

		var value = Assert.NotNull(result);
		Assert.Equal("1.27.5", value.Version);
		Assert.Equal(new Path("C:/Users/Me/sdk/go1.27.5/"), value.GoRoot);
		Assert.Equal(new Path("C:/Users/Me/sdk/go1.27.5/bin/go"), value.GoExecutable);
		Assert.Equal(
			new Path("C:/Users/Me/sdk/go1.27.5/pkg/tool/linux_amd64/"),
			value.ToolDirectory);
		Assert.Equal(new Path("C:/Users/Me/go/pkg/mod/"), value.ModCache);
		Assert.Equal("linux", value.OS);
		Assert.Equal("amd64", value.Arch);
		Assert.Equal(
			[
				new Path("C:/Users/Me/sdk/go1.27.5/"),
				new Path("C:/Users/Me/go/pkg/mod/"),
			],
			value.SourceDirectories);

		// Verify expected logs
		Assert.Equal(
			[
				"INFO: which go",
				"INFO: Check Go SDK Directory: C:/Users/Me/sdk/",
				"INFO: Found Go Toolchain: C:/Users/Me/sdk/go1.9.7/",
				"INFO: Found Go Toolchain: C:/Users/Me/sdk/go1.27.5/",
				"INFO: Found Go Toolchain: C:/Users/Me/sdk/go1.27rc1/",
				"HIGH: Using Go: C:/Users/Me/sdk/go1.27.5/bin/go",
				"INFO: env GOTOOLCHAIN=local GOFLAGS= \"C:/Users/Me/sdk/go1.27.5/bin/go\" env -json GOROOT GOVERSION GOMODCACHE GOHOSTOS GOHOSTARCH",
				"INFO: Found Go: 1.27.5 C:/Users/Me/sdk/go1.27.5/",
			],
			testListener.Messages);

		// Verify expected file system requests
		Assert.Equal(
			[
				"GetUserProfileDirectory",
				"Exists: C:/Users/Me/sdk/",
				"GetChildDirectories: C:/Users/Me/sdk/",
				"Exists: C:/Users/Me/sdk/go1.9.7/bin/go",
				"Exists: C:/Users/Me/sdk/go1.27.5/bin/go",
				"Exists: C:/Users/Me/sdk/go1.27rc1/bin/go",
				"Exists: C:/Users/Me/sdk/go1.28.0/bin/go",
				"Exists: C:/Users/Me/sdk/go1.27.5/bin/go",
			],
			mockFileSystem.Requests);
	}

	[Fact]
	public async Task TryFindGoAsync_Linux_Missing()
	{
		// Register the test listener
		var testListener = new TestTraceListener();
		using var scopedTraceListener = new ScopedTraceListenerRegister(testListener);

		var mockProcessManager = new MockProcessManager();
		using var scopedProcessManager = new ScopedSingleton<IProcessManager>(mockProcessManager);

		var mockFileSystem = new MockFileSystem();
		using var scopedFileSystem = new ScopedSingleton<IFileSystem>(mockFileSystem);

		var result = await GoSDKUtilities.TryFindGoAsync(OSPlatform.Linux);

		Assert.Null(result);

		// Verify expected logs
		Assert.Equal(
			[
				"INFO: which go",
				"INFO: Check Go SDK Directory: C:/Users/Me/sdk/",
				"HIGH: Could not find go",
			],
			testListener.Messages);

		// Verify expected file system requests
		Assert.Equal(
			[
				"GetUserProfileDirectory",
				"Exists: C:/Users/Me/sdk/",
			],
			mockFileSystem.Requests);

		// Verify expected process requests
		Assert.Equal(
			[
				"CreateProcess: 1 [./] which go",
				"ProcessStart: 1",
				"WaitForExit: 1",
				"GetStandardOutput: 1",
				"GetStandardError: 1",
				"GetExitCode: 1",
			],
			mockProcessManager.Requests);
	}
}

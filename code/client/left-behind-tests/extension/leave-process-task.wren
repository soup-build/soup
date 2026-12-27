// <copyright file="leave-process-task.wren" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

import "soup" for Soup, SoupTask

/// <summary>
/// Adds an operation that starts a program and ends without waiting for it
/// </summary>
class LeaveProcessTask is SoupTask {
	static runBefore { [] }
	static runAfter { [
		"BuildTask"
	] }

	static evaluate() {
		var name
		var executable
		var arguments
		if (Soup.globalState["Context"]["HostPlatform"] == "Windows") {
			name = "ping.exe"
			executable = "C:/Windows/System32/cmd.exe"

			// One argument, Soup does not add quotes when there are some already. The whole path,
			// an operation has no PATH and start waits in a dialog when it finds nothing.
			arguments = [ "/c start \"\" /b C:\\Windows\\System32\\ping.exe -n 60 127.0.0.1" ]
		} else {
			name = "sleep"
			executable = "/usr/bin/bash"
			arguments = [ "-c", "sleep 60 & exit 0" ]
		}

		var approvedProcesses = []
		if (Soup.globalState["Recipe"]["IsApproved"]) {
			approvedProcesses.add({
				"Name": name,
				"Reason": "The test leaves it running",
			})
		}

		Soup.createOperation(
			"Leave Process",
			executable,
			arguments,
			Soup.globalState["Context"]["TargetDirectory"],
			[],
			[],
			approvedProcesses)
	}
}

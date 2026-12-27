// <copyright file="release-options.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "shared-options.h"

namespace Soup::Client {
	/// <summary>
	/// Release Command Options
	/// </summary>
	// TODO: [Verb("release")]
	class ReleaseOptions : public SharedOptions {
	public:
		/// <summary>
		/// Gets or sets the path to release
		/// </summary>
		// [[Args::Option("path", Index = 0, HelpText = "Path to the package to release.")]]
		std::string Path;

		/// <summary>
		/// Gets or sets a value indicating the owner
		/// </summary>
		// [[Args::Option('o', "owner", Default = false, HelpText = "Owner.")]]
		std::string Owner;

		/// <summary>
		/// Gets or sets a value indicating whether an operation that leaves a process running
		/// that is not approved only gives a warning. Temporary, until the build extensions
		/// approve the processes of their tools.
		/// </summary>
		// [[Args::Option("warnLeftBehind", Default = false, HelpText = "Only warn about processes
		// that an operation leaves running.")]]
		bool WarnLeftBehind;

		/// <summary>
		/// Gets or sets a value indicating what flavor to use
		/// </summary>
		// [[Args::Option('f', "flavor", Default = false, HelpText = "Flavor.")]]
		std::string Flavor;

		/// <summary>
		/// Gets or sets a value indicating what target architecture
		/// </summary>
		// [[Args::Option('a', "architecture", Default = false, HelpText = "Architecture.")]]
		std::string Architecture;
	};
}

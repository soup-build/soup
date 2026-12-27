Name: 'soup-generate'
Language: 'C++|0'
Type: 'Executable'
Version: 1.0.0
# For the tests in generate-host-tests
PublicHeaders: [
	{
		Root: './'
		Target: 'soup-generate/'
		Files: [
			'extension-task-details.h'
			'generate-host.h'
			'generate-state.h'
			'operation-graph-generator.h'
		]
	}
]
Dependencies: {
	Runtime: [
		'../client/core/'
		'mwasplund|opal@0'
	]
}
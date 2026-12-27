Name: 'soup-generate-test'
Language: 'C++|0'
Type: 'Executable'
Version: 1.0.0
# For the tests in generate-host-tests
PublicHeaders: [
	{
		Root: './'
		Target: 'soup-generate-test/'
		Files: [
			'generate-test-host.h'
		]
	}
]
Dependencies: {
	Runtime: [
		'../client/core/'
		'mwasplund|opal@0'
	]
}
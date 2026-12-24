Name: 'monitor-host-tests'
Language: 'C++|0'
Version: 1.0.0
Type: 'Executable'
Source: [
	'main.cpp'
]
Dependencies: {
	Runtime: [
		'../host/'
		'mwasplund|opal@0'
		'mwasplund|soup-test-assert@0'
	]
}

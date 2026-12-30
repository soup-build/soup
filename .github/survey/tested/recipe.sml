Name: 'survey-tested'
Language: 'C++|0'
Version: 1.0.0
Source: [
	'calculator.cpp'
]
Dependencies: {
	Build: [
		'mwasplund|soup-test-cpp@0'
	]
}
Tests: {
	Source: [
		'tests/**/*.cpp'
	]
}

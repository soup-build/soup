#include <iostream>

int Add(int left, int right);

int main() {
	std::cout << "Survey test ran" << std::endl;
	return Add(1, 2) == 3 ? 0 : 1;
}

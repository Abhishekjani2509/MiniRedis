#include "miniredis/version.hpp"
#include <iostream>
int main() { std::cout << "MiniRedis " << miniredis::version() << "\n"; }

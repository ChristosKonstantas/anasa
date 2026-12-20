#include <exception>
#include <iostream>

#include "InferenceBenchmark.hpp"

int main(int argc, char** argv)
{
    try
    {
        InferenceBenchmark benchmark;
        return benchmark.run(argc, argv);
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
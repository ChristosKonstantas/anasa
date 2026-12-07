#include <exception>
#include <iostream>

#include "RaceCheck.hpp"

int main(int argc, char** argv)
{
    try
    {
        anasa::RaceCheck raceCheck;
        return raceCheck.run(argc, argv);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "race-check failed: " << exception.what() << '\n';
        return 1;
    }
}
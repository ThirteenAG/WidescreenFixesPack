module;

#include "stdafx.h"
#include "Shared/MovieColors.hpp"

export module Movies;

class Movies
{
public:
    Movies()
    {
        WFP::onInitEventAsync() += MovieColors::Hook;
    }
} Movies;

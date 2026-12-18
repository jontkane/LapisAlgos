#pragma once
#ifndef CSMALGORITHM_HPP
#define CSMALGORITHM_HPP

#include"algos_pch.hpp"
#include"CsmMaker.hpp"


namespace lapis {

    //This class allows you to store a configuration of a CsmMaker and repeatedly build new instances of it with different requested alignments
    class CsmAlgorithm {
    public:
        using Factory = std::function<std::unique_ptr<CsmMaker>(const Alignment&)>;

        CsmAlgorithm(Factory factory);

        //returns a CsmAlgorithm based on the max height algorithm
        static CsmAlgorithm maxHeight(coord_t footprintDiameterCsmXYUnits = 0);

        std::unique_ptr<CsmMaker> build(const Alignment& alignment) const;
    private:
        Factory _factory;
    };
}

#endif
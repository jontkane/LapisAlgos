#pragma once
#ifndef CSMSMOOTHER_HPP
#define CSMSMOOTHER_HPP

#include"algos_pch.hpp"
#include"algos_types.hpp"

namespace lapis {
    class CsmSmoother {
    public:
        explicit CsmSmoother(int smoothWindow);

        Raster<csm_t> operator()(const Raster<csm_t>& r) const;

    private:
        int _smoothWindow;
    };
}

#endif
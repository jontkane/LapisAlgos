#include"CsmAlgorithm.hpp"
#include"CsmMaxHeight.hpp"

namespace lapis {
    CsmAlgorithm::CsmAlgorithm(Factory factory)
    {
        if (!factory) {
            throw std::invalid_argument("CsmAlgorithm factory cannot be null");
        }
        _factory = std::move(factory);
    }

    CsmAlgorithm CsmAlgorithm::maxHeight(
        coord_t footprintDiameterCsmXYUnits)
    {
        return CsmAlgorithm(
            [footprintDiameterCsmXYUnits](const Alignment& alignment)
            {
                return std::make_unique<CsmMaxHeight>(alignment, footprintDiameterCsmXYUnits);
            });
    }

    std::unique_ptr<CsmMaker> CsmAlgorithm::build(const Alignment& alignment) const
    {
        return _factory(alignment);
    }

}
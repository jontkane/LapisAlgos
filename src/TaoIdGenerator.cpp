#include"TaoIdGenerator.hpp"

namespace lapis {
    TaoIdGenerator::TaoIdGenerator(taoid_t startAt, taoid_t increaseBy)
        : _currentId(startAt), _increaseBy(increaseBy)
    {
        if (increaseBy <= 0) {
            throw std::invalid_argument("increaseBy must be greater than 0");
        }
    }
    taoid_t TaoIdGenerator::nextId()
    {
        taoid_t toReturn = _currentId;
        _currentId += _increaseBy;
        return toReturn;
    }
}
#pragma once
#include "Matrix.h"

namespace hw {

// Reads the 5x7 key matrix: one column driven LOW at a time, rows with pull-ups.
class MatrixScanner {
public:
    void begin();
    void scan(kb::MatrixState out);
};

}  // namespace hw

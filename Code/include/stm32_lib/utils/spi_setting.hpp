#pragma once

// These functions do not enable clock for spi
// Now it support only GPIO5 as CSK and GPIO7 as MOSI

namespace utils {

    void setUpMasterSPI_5_7();

}
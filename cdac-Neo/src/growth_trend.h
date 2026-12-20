#ifndef NDM_GROWTH_TREND_H
#define NDM_GROWTH_TREND_H

#include "../include/ndm_types.h"

class GrowthTrendEngine {
public:
    // Analyze current assessment against historical points (newest-first, up to NDM_MAX_HISTORY)
    static void analyze(const NdmAssessmentRecord& cur,
                        const NdmHistoryPoint* histNewestFirst, uint8_t histCount,
                        NdmTrendReport& out);
};

#endif // NDM_GROWTH_TREND_H

// The one next step, for every way the work can stand.
//
// NEGATIVE CHECKS (2026-12-31), both red: a file that no longer matches not said, and
// tiling said only after the single places.

#include "NextStep.h"

#include <iostream>

namespace {
int failures = 0;
void says(const WorkStands &stands, const char *part, const char *name) {
    if (!nextStep(stands).contains(QString::fromUtf8(part))) {
        std::cerr << "FAILED: " << name << ": " << nextStep(stands).toStdString() << "\n";
        failures++;
    }
}
} // namespace

int main() {
    WorkStands s;
    says(s, "open a pattern", "nothing is open");
    s.patternOpen = true;
    says(s, "export the pattern", "a pattern that can be made");
    s.cannotBeMade = 1;
    says(s, "1 place cannot", "one place cannot be made");
    s.cannotBeMade = 7;
    says(s, "7 places cannot", "several places cannot be made");
    s.needsTiling = true;
    says(s, "in one application", "tiling comes before single places");
    s.exported = "a.stl";
    says(s, "a.stl is exported", "after an export the next step is the specimen");
    s.changedSinceExport = true;
    says(s, "changed since a.stl", "a file that no longer matches the settings is said");
    return failures == 0 ? 0 : 1;
}

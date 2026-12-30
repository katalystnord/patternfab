#include "NextStep.h"

#include <QCoreApplication>

QString nextStep(const WorkStands &s) {
    const auto say = [](const char *text) { return QCoreApplication::translate("NextStep", text); };
    if (!s.patternOpen) {
        return say("Next: open a pattern, or make a calibration board or code markers.");
    }
    // A file that no longer matches the settings comes first: it may be at the printer already.
    if (!s.exported.isEmpty() && s.changedSinceExport) {
        return say("The settings have changed since %1 was exported. Next: export it again.").arg(s.exported);
    }
    if (!s.exported.isEmpty()) {
        return say("%1 is exported. Next: make it, put it on the specimen, and measure in SurView.").arg(s.exported);
    }
    if (s.needsTiling) {
        return say("Next: get a pattern that covers the specimen in one application. Repeated, this one misleads "
                   "the measurement.");
    }
    if (s.cannotBeMade == 1) {
        return say("1 place cannot be made within these limits. Next: see the report, or export anyway.");
    }
    if (s.cannotBeMade > 1) {
        return say("%1 places cannot be made within these limits. Next: see the report, or export anyway.")
            .arg(s.cannotBeMade);
    }
    return say("Next: export the pattern for the way you will make it.");
}

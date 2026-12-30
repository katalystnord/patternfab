#pragma once

#include <QString>

// Where the work on a pattern stands, and the one step that comes next. Free of
// widgets, so that every case can be tested.
struct WorkStands {
    bool patternOpen = false;
    bool needsTiling = false;       // does not cover the specimen in one application
    int cannotBeMade = 0;           // speckles too small, or too close together
    QString exported;               // the last file written, empty for none
    bool changedSinceExport = false;
};

QString nextStep(const WorkStands &stands);

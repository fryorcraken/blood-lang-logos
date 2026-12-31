#pragma once

#include "logos_module_context.h"
#include "rep_blood_census_ui_source.h"

#include <string>

// Reads the `blood_census` module and hands the result to the view, again after each change.
class BloodCensusUiBackend : public BloodCensusUiSimpleSource, public LogosModuleContext
{
public:
    void setFilter(QString filter) override;
    void refresh() override;

protected:
    void onContextReady() override;

private:
    void readModules();
    void failed(const std::string& message);

    QString m_filter;
    // Counts module reads, so that an answer to an older filter is dropped.
    quint64 m_read = 0;
};

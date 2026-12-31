#include "blood_census_ui_backend.h"

#include "logos_sdk.h"

#include <QCoreApplication>
#include <QPointer>

namespace {

const Timeout kReadTimeout(10000);

QVariantMap toMap(const BloodCensus::Summary& s)
{
    return {{QStringLiteral("total"), s.total},
            {QStringLiteral("running"), s.running},
            {QStringLiteral("mostUsed"), s.most_used.value_or(QString())},
            {QStringLiteral("missing"), s.missing},
            {QStringLiteral("changes"), s.changes}};
}

QVariantMap toMap(const BloodCensus::Entry& e)
{
    return {{QStringLiteral("name"), e.name},
            {QStringLiteral("type"), e.type},
            {QStringLiteral("version"), e.version},
            {QStringLiteral("state"), e.state},
            {QStringLiteral("needs"), e.dependencies.join(QStringLiteral(", "))},
            {QStringLiteral("neededBy"), e.dependents.join(QStringLiteral(", "))}};
}

} // namespace

void BloodCensusUiBackend::onContextReady()
{
    // An event can arrive on another thread, and no module may be called from inside one.
    QPointer<BloodCensusUiBackend> self(this);
    modules().blood_census.onChanged([self](const QString&, const QString&, qulonglong) {
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self] {
            if (self) self->refresh();
        }, Qt::QueuedConnection);
    });
    refresh();
}

void BloodCensusUiBackend::setFilter(QString filter)
{
    m_filter = filter.trimmed();
    readModules();
}

void BloodCensusUiBackend::refresh()
{
    QPointer<BloodCensusUiBackend> self(this);
    modules().blood_census.summaryAsyncResult(
        [self](logos::AsyncResult<BloodCensus::Summary> r) {
            if (!self) return;
            if (!r.ok()) return self->failed(r.error.message);
            self->setSummary(toMap(r.value));
            self->readModules();
        },
        kReadTimeout);
}

void BloodCensusUiBackend::readModules()
{
    const quint64 read = ++m_read;
    const auto filter = m_filter.isEmpty() ? std::nullopt : std::make_optional(m_filter);
    QPointer<BloodCensusUiBackend> self(this);
    modules().blood_census.modulesAsyncResult(
        filter,
        [self, read](logos::AsyncResult<QList<BloodCensus::Entry>> r) {
            if (!self || read != self->m_read) return;
            if (!r.ok()) return self->failed(r.error.message);
            QVariantList rows;
            for (const auto& entry : r.value) rows.append(toMap(entry));
            self->setEntries(rows);
            self->setError(QString());
            self->setLoaded(true);
        },
        kReadTimeout);
}

void BloodCensusUiBackend::failed(const std::string& message)
{
    setError(message.empty() ? QStringLiteral("The census module did not answer.") : QString::fromStdString(message));
    setLoaded(true);
}

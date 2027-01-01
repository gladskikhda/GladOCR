#include "app/I18n.h"

#include "config/SettingsStore.h"
#include "gladllm/ModuleResources.h"
#include "gladui/ModuleResources.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace gladocr {

I18n::I18n(const SettingsStore &settings, QObject *parent) : QObject(parent), m_settings(settings) {}

QString I18n::resolve(const QString &requested)
{
    if (requested == QLatin1String("system")) {
        const QLocale::Language lang = QLocale::system().language();
        return lang == QLocale::Russian ? QStringLiteral("ru") : QStringLiteral("en");
    }
    return requested;
}

void I18n::applyInitial()
{
    install(resolve(m_settings.language()));
    emit languageApplied();
}

void I18n::setLanguage(const QString &language)
{
    install(resolve(language));
    emit languageApplied();
}

void I18n::install(const QString &language)
{
    if (m_appTranslator) {
        QCoreApplication::removeTranslator(m_appTranslator);
        delete m_appTranslator;
        m_appTranslator = nullptr;
    }
    if (m_moduleTranslator) {
        QCoreApplication::removeTranslator(m_moduleTranslator);
        delete m_moduleTranslator;
        m_moduleTranslator = nullptr;
    }
    if (m_uiTranslator) {
        QCoreApplication::removeTranslator(m_uiTranslator);
        delete m_uiTranslator;
        m_uiTranslator = nullptr;
    }
    if (m_qtTranslator) {
        QCoreApplication::removeTranslator(m_qtTranslator);
        delete m_qtTranslator;
        m_qtTranslator = nullptr;
    }

    if (language != QLatin1String("ru"))
        return;  // "en" (and unknown values): source strings are English.

    m_appTranslator = new QTranslator(this);
    if (m_appTranslator->load(QStringLiteral(":/i18n/gladocr_ru.qm"))) {
        QCoreApplication::installTranslator(m_appTranslator);
    } else {
        // The catalog did not reach the app: the whole interface would stay
        // in English, and nothing else would say so.
        qWarning("The Russian catalog is missing from the app (%s)", qPrintable(QStringLiteral(":/i18n/gladocr_ru.qm")));
        delete m_appTranslator;
        m_appTranslator = nullptr;
        emit catalogMissing();
    }

    m_moduleTranslator = gladllm::createTranslator(QLocale(QLocale::Russian), this).release();
    if (m_moduleTranslator) {
        QCoreApplication::installTranslator(m_moduleTranslator);
    } else {
        qWarning("The gladllm Russian catalog is missing");
    }

    m_uiTranslator = gladui::createTranslator(QLocale(QLocale::Russian), this).release();
    if (m_uiTranslator) {
        QCoreApplication::installTranslator(m_uiTranslator);
    } else {
        qWarning("The gladui Russian catalog is missing");
    }

    m_qtTranslator = new QTranslator(this);
    const QString dir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (m_qtTranslator->load(QLocale(QLocale::Russian), QStringLiteral("qtbase"), QStringLiteral("_"), dir)) {
        QCoreApplication::installTranslator(m_qtTranslator);
    } else {
        delete m_qtTranslator;
        m_qtTranslator = nullptr;
    }
}

}  // namespace gladocr

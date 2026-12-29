// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "ayu/features/translator/implementations/base.h"

#include <memory>

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtNetwork/QNetworkAccessManager>

namespace Ayu::Translator {

class YandexTranslator final : public MultiThreadTranslator {
	Q_OBJECT

public:
	static YandexTranslator &Instance();

	[[nodiscard]] QSet<QString> supportedLanguages() const override;

	[[nodiscard]] QPointer<QNetworkReply> startSingleTranslation(
		const MultiThreadArgs &args) override;

private:
	explicit YandexTranslator(QObject *parent = nullptr);

	[[nodiscard]] not_null<QNetworkAccessManager*> ensureNam();
	void releaseNamIfIdle();

	std::unique_ptr<QNetworkAccessManager> _nam;
	int _activeRequests = 0;
	QString _uuid;

};

} // namespace Ayu::Translator

/*
 * Copyright (c) 2023 dresden elektronik ingenieurtechnik gmbh.
 * All rights reserved.
 *
 * The software in this package is published under the terms of the BSD
 * style license a copy of which has been included with this distribution in
 * the LICENSE.txt file.
 *
 */

#include "password.h"
#include <deconz/dbg_trace.h>
#include <deconz/u_library.h>
#include <deconz/util.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>

typedef char *(*lib_crypt_fn)(const char *phrase, const char *setting);
static lib_crypt_fn crypt_fn = nullptr;

static const int kPbkdf2Iterations = 120000;
static const int kPbkdf2KeyLen = 32;

static bool hardeningEnabled()
{
    return deCONZ::appArgumentNumeric(QLatin1String("--hardening"), 0) == 1;
}

static bool storedIsPbkdf2(const std::string &stored)
{
    return stored.compare(0, 14, "pbkdf2-sha256$") == 0;
}

static QByteArray pbkdf2(const std::string &str, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                              QByteArray::fromStdString(str),
                                              salt,
                                              kPbkdf2Iterations,
                                              kPbkdf2KeyLen);
}

static std::string legacyCrypt(const std::string &str)
{
#ifndef _WIN32
    const char *pwsalt = "$1$8282jdkmskwiu29291"; // $1$ for MD5

    if (!crypt_fn)
    {
        void *lib = U_library_open("libcrypt");

        if (lib)
        {
            crypt_fn = reinterpret_cast<lib_crypt_fn>(U_library_symbol(lib, "crypt"));
        }
        else
        {
            DBG_Printf(DBG_ERROR, "failed to load libcrypt\n");
        }
    }

    if (crypt_fn)
    {
        const char *enc = crypt_fn(str.c_str(), pwsalt);

        if (enc)
        {
            return enc;
        }
    }
#endif
    return std::string();
}

std::string CRYPTO_EncryptGatewayPassword(const std::string &str)
{
    // Default keeps the hash format a main build can verify.
    if (!hardeningEnabled())
    {
        const std::string legacy = legacyCrypt(str);
        return legacy.empty() ? str : legacy;
    }

    QByteArray salt(16, Qt::Uninitialized);
    for (int i = 0; i < salt.size(); ++i)
    {
        salt[i] = static_cast<char>(QRandomGenerator::system()->generate() & 0xff);
    }

    const QByteArray key = pbkdf2(str, salt);
    return QStringLiteral("pbkdf2-sha256$%1$%2$%3")
        .arg(kPbkdf2Iterations)
        .arg(QString::fromLatin1(salt.toHex()))
        .arg(QString::fromLatin1(key.toHex()))
        .toStdString();
}

bool CRYPTO_VerifyGatewayPassword(const std::string &str, const std::string &stored)
{
    if (stored.empty() || str.empty())
    {
        return false;
    }

    const QString storedText = QString::fromStdString(stored);
    if (storedText.startsWith(QLatin1String("pbkdf2-sha256$")))
    {
        const QStringList parts = storedText.split(QLatin1Char('$'));
        if (parts.size() != 4)
        {
            return false;
        }

        bool ok = false;
        const int iterations = parts[1].toInt(&ok);
        if (!ok || iterations <= 0)
        {
            return false;
        }

        const QByteArray salt = QByteArray::fromHex(parts[2].toLatin1());
        const QByteArray expect = QByteArray::fromHex(parts[3].toLatin1());
        const QByteArray actual = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                                                     QByteArray::fromStdString(str),
                                                                     salt,
                                                                     iterations,
                                                                     expect.size());
        return actual.size() == expect.size() && actual == expect;
    }

    const std::string legacy = legacyCrypt(str);
    if (!legacy.empty() && legacy == stored)
    {
        return true;
    }

    // Older Windows installs stored the client hash directly.
    return str == stored;
}

bool CRYPTO_GatewayPasswordNeedsRehash(const std::string &stored)
{
    if (stored.empty())
    {
        return false;
    }

    const bool pbkdf2 = storedIsPbkdf2(stored);
    // With hardening, upgrade legacy hashes. Without it, rewrite PBKDF2
    // hashes back to the format a main build can verify.
    return hardeningEnabled() ? !pbkdf2 : pbkdf2;
}

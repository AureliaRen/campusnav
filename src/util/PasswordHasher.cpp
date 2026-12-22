#include "PasswordHasher.h"

#include <QPasswordDigestor>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QStringList>

namespace PasswordHasher {

namespace {
constexpr int kSaltBytes = 16;
constexpr int kKeyBytes = 32;
constexpr int kIterations = 100000;

// 常数时间比较，避免时序侧信道（教学项目亦遵循最佳实践）
bool constantTimeEquals(const QByteArray& a, const QByteArray& b) {
    if (a.size() != b.size()) return false;
    uchar diff = 0;
    for (int i = 0; i < a.size(); ++i) {
        diff |= static_cast<uchar>(a.at(i)) ^ static_cast<uchar>(b.at(i));
    }
    return diff == 0;
}
} // namespace

QString hashPassword(const QString& plain) {
    QByteArray salt(kSaltBytes, 0);
    for (int i = 0; i < kSaltBytes; ++i) {
        salt[i] = static_cast<char>(QRandomGenerator::system()->generate() & 0xFF);
    }
    const QByteArray key = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, plain.toUtf8(), salt, kIterations, kKeyBytes);
    return QStringLiteral("pbkdf2$%1$%2$%3")
        .arg(kIterations)
        .arg(QString::fromLatin1(salt.toHex()))
        .arg(QString::fromLatin1(key.toHex()));
}

bool verifyPassword(const QString& plain, const QString& stored) {
    const QStringList parts = stored.split(QLatin1Char('$'));
    if (parts.size() != 4 || parts.at(0) != QLatin1String("pbkdf2")) {
        return false;  // 格式不符：直接判失败，不抛异常
    }
    bool okIter = false;
    const int iterations = parts.at(1).toInt(&okIter);
    if (!okIter || iterations <= 0) return false;

    const QByteArray salt = QByteArray::fromHex(parts.at(2).toLatin1());
    const QByteArray expect = QByteArray::fromHex(parts.at(3).toLatin1());
    if (salt.isEmpty() || expect.isEmpty()) return false;

    const QByteArray actual = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, plain.toUtf8(), salt, iterations, expect.size());
    return constantTimeEquals(actual, expect);
}

} // namespace PasswordHasher

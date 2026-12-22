#pragma once
// PasswordHasher.h —— 密码带盐哈希
//
// 课程要求：登录密码不得明文保存，使用适合密码存储的带盐哈希方案，
// 不自行设计密码算法。本工程采用标准 PBKDF2-HMAC-SHA256：
//   Qt 侧：QPasswordDigestor::deriveKeyPbkdf2（Qt6 内置标准实现；
//          Qt 6.11 起由 deriveKeyPbkdf2Sha256 改名为通用形式，算法作参数）
//   种子脚本侧：Python hashlib.pbkdf2_hmac（同标准，二者结果一致）
//
// 存储格式（admin_user.password_hash 字段）：
//   pbkdf2$<迭代次数>$<盐 hex>$<密钥 hex>
// 校验时按盐重算并常数时间比较，不比较明文。

#include <QString>

namespace PasswordHasher {

// 生成新密码的存储串（随机 16 字节盐，100000 次迭代，32 字节密钥）
QString hashPassword(const QString& plain);

// 校验明文密码是否与存储串匹配
bool verifyPassword(const QString& plain, const QString& stored);

} // namespace PasswordHasher

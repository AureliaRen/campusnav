-- ============================================================
-- create_app_user.sql —— 可选：创建最小权限的应用账号
-- 推荐：应用程序不使用 root 连库，只授予 campus_nav 库的增删改查权限。
-- 执行：mysql -u root -p < sql/create_app_user.sql
-- 之后请把 config/db_config.ini 中的 user/password 改成这里的账号。
-- ============================================================

USE mysql;

-- 注意：把下面的占位密码改成你自己的强密码再执行；
-- 若修改了密码，请同步更新 config/db_config.ini 的 password 项。
CREATE USER IF NOT EXISTS 'campus_app'@'localhost' IDENTIFIED BY 'ChangeMe_Strong@123';

GRANT SELECT, INSERT, UPDATE, DELETE ON campus_nav.* TO 'campus_app'@'localhost';
FLUSH PRIVILEGES;

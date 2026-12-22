-- ============================================================
-- upgrade_v2_campus.sql —— 从 v1（单校区）升级到 v2（双校区）
-- 执行：mysql -u root -p < sql/upgrade_v2_campus.sql
--
-- 变更内容：place 表新增 campus 字段（东校区/西校区），
-- 已有数据默认归到「东校区」，不影响旧记录。
-- 应用账号 campus_app 没有 ALTER 权限，本脚本必须用 root 执行一次。
-- ============================================================

USE campus_nav;

-- 幂等：已存在 campus 列时跳过（MySQL 8.0 不支持 ADD COLUMN IF NOT EXISTS，
-- 用 information_schema 判断后再决定是否执行）
SET @has_col := (
    SELECT COUNT(*) FROM information_schema.COLUMNS
    WHERE TABLE_SCHEMA = 'campus_nav' AND TABLE_NAME = 'place' AND COLUMN_NAME = 'campus'
);

SET @ddl := IF(@has_col = 0,
    'ALTER TABLE place ADD COLUMN campus ENUM(''东校区'',''西校区'') NOT NULL DEFAULT ''东校区'' COMMENT ''所属校区'' AFTER name',
    'SELECT ''campus 列已存在，跳过'' AS msg');
PREPARE stmt FROM @ddl;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 索引同样幂等
SET @has_idx := (
    SELECT COUNT(*) FROM information_schema.STATISTICS
    WHERE TABLE_SCHEMA = 'campus_nav' AND TABLE_NAME = 'place' AND INDEX_NAME = 'idx_place_campus'
);
SET @ddl2 := IF(@has_idx = 0,
    'ALTER TABLE place ADD INDEX idx_place_campus (campus)',
    'SELECT ''idx_place_campus 已存在，跳过'' AS msg');
PREPARE stmt2 FROM @ddl2;
EXECUTE stmt2;
DEALLOCATE PREPARE stmt2;

-- 校验
SELECT campus, COUNT(*) AS places FROM place GROUP BY campus;

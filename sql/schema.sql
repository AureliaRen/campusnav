-- ============================================================
-- schema.sql —— 建库建表脚本（MySQL 8.0）
-- 执行方式：mysql -u root -p < sql/schema.sql
-- 特点：
--   * place / road / road_point / admin_user 四张表，InnoDB + utf8mb4；
--   * place 增加 campus 字段（东校区/西校区），两校区道路网互不相连；
--   * road 表以 CHECK (place_a < place_b) 规范化存储无向道路，
--     配合 UNIQUE(place_a, place_b) 保证「一对地点最多一条道路」；
--   * road_point 存道路的中间折点，按 seq 顺序连线即得到道路的
--     真实走向（沿校园真实道路走，不是两点直线）；无折点的道路
--     （管理员手工新建）直接按端点直线绘制；
--   * CHECK 约束由 MySQL 8.0.16+ 真实强制执行；
--   * 外键保留（RESTRICT），删除地点的关联道路在应用层事务中显式完成，
--     折点随道路级联删除（ON DELETE CASCADE）。
-- ============================================================

CREATE DATABASE IF NOT EXISTS campus_nav
    DEFAULT CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE campus_nav;

-- ---------------- 地点表（图顶点） ----------------
CREATE TABLE IF NOT EXISTS place (
    id          INT AUTO_INCREMENT PRIMARY KEY COMMENT '地点编号，系统生成',
    name        VARCHAR(50)  NOT NULL COMMENT '名称，唯一，非空',
    campus      ENUM('东校区','西校区') NOT NULL DEFAULT '东校区' COMMENT '所属校区',
    category    ENUM('教学','生活','运动','出入口','其他') NOT NULL DEFAULT '其他' COMMENT '类别',
    description VARCHAR(200) NULL COMMENT '简介，选填',
    pos_x       DOUBLE NOT NULL COMMENT '地图坐标X，逻辑画布0~1000',
    pos_y       DOUBLE NOT NULL COMMENT '地图坐标Y，逻辑画布0~700',
    created_at  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '创建时间',
    UNIQUE KEY uk_place_name (name),
    KEY idx_place_campus (campus),
    CHECK (pos_x >= 0 AND pos_x <= 1000),
    CHECK (pos_y >= 0 AND pos_y <= 700)
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COMMENT = '校园地点';

-- ---------------- 道路表（无向带权边） ----------------
CREATE TABLE IF NOT EXISTS road (
    id        INT AUTO_INCREMENT PRIMARY KEY COMMENT '道路编号，系统生成',
    place_a   INT NOT NULL COMMENT '端点A（规范化 place_a < place_b）',
    place_b   INT NOT NULL COMMENT '端点B',
    length_m  INT NOT NULL COMMENT '道路长度（米），正整数',
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '创建时间',
    UNIQUE KEY uk_road_pair (place_a, place_b),
    CONSTRAINT chk_road_order CHECK (place_a < place_b),
    CONSTRAINT chk_road_length CHECK (length_m > 0),
    CONSTRAINT fk_road_a FOREIGN KEY (place_a) REFERENCES place (id),
    CONSTRAINT fk_road_b FOREIGN KEY (place_b) REFERENCES place (id)
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COMMENT = '校园道路（无向，一对地点最多一条）';

-- ---------------- 道路折点表（道路几何） ----------------
-- 一条道路的完整走向 = 端点A -> seq 升序的折点 -> 端点B。
-- 折点来自真实路网节点；没有折点的道路就是端点直线，
-- 因此本表可为空，不强制每条道路都有折点。
CREATE TABLE IF NOT EXISTS road_point (
    road_id   INT NOT NULL COMMENT '所属道路',
    seq       INT NOT NULL COMMENT '顺序号，从 1 开始，沿 place_a -> place_b 方向',
    pos_x     DOUBLE NOT NULL COMMENT '折点坐标X，逻辑画布0~1000',
    pos_y     DOUBLE NOT NULL COMMENT '折点坐标Y，逻辑画布0~700',
    PRIMARY KEY (road_id, seq),
    CONSTRAINT fk_point_road FOREIGN KEY (road_id) REFERENCES road (id)
        ON DELETE CASCADE,
    CONSTRAINT chk_point_seq CHECK (seq >= 1),
    CONSTRAINT chk_point_x CHECK (pos_x >= 0 AND pos_x <= 1000),
    CONSTRAINT chk_point_y CHECK (pos_y >= 0 AND pos_y <= 700)
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COMMENT = '道路折点（道路的真实走向）';

-- ---------------- 管理员账号表 ----------------
-- password_hash 格式：pbkdf2$<迭代次数>$<盐hex>$<密钥hex>
-- 算法：PBKDF2-HMAC-SHA256（Qt QPasswordDigestor 标准实现，不自行设计算法）
CREATE TABLE IF NOT EXISTS admin_user (
    id            INT AUTO_INCREMENT PRIMARY KEY,
    username      VARCHAR(50)  NOT NULL COMMENT '用户名，唯一',
    password_hash VARCHAR(200) NOT NULL COMMENT 'PBKDF2 带盐哈希，绝不明文',
    created_at    DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE KEY uk_admin_name (username)
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COMMENT = '管理员账号';

-- =====================================================================
-- Donation Management System - Database Schema
-- Target: MySQL 8.0+
-- =====================================================================

DROP DATABASE IF EXISTS donation_management;
CREATE DATABASE donation_management
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE donation_management;

-- ---------------------------------------------------------------------
-- Table: donors
-- ---------------------------------------------------------------------
CREATE TABLE donors (
    donor_id            INT AUTO_INCREMENT PRIMARY KEY,
    name                VARCHAR(150)        NOT NULL,
    donor_type          ENUM('Individual', 'Corporate') NOT NULL DEFAULT 'Individual',
    contact             VARCHAR(150)        NOT NULL,
    registration_date   DATE                NOT NULL,
    created_at          TIMESTAMP           DEFAULT CURRENT_TIMESTAMP,
    updated_at          TIMESTAMP           DEFAULT CURRENT_TIMESTAMP
                                             ON UPDATE CURRENT_TIMESTAMP,

    CONSTRAINT chk_donor_name_not_empty CHECK (CHAR_LENGTH(TRIM(name)) > 0),
    INDEX idx_donor_type (donor_type),
    INDEX idx_donor_name (name)
) ENGINE = InnoDB;

-- ---------------------------------------------------------------------
-- Table: fund_categories  (lookup table for donation categories)
-- ---------------------------------------------------------------------
CREATE TABLE fund_categories (
    category_id     INT AUTO_INCREMENT PRIMARY KEY,
    category_name   VARCHAR(100) NOT NULL UNIQUE
) ENGINE = InnoDB;

INSERT INTO fund_categories (category_name) VALUES
    ('Disaster Relief'),
    ('Education'),
    ('Healthcare'),
    ('Environment'),
    ('Community Development'),
    ('General Fund');

-- ---------------------------------------------------------------------
-- Table: donations
-- ---------------------------------------------------------------------
CREATE TABLE donations (
    donation_id     INT AUTO_INCREMENT PRIMARY KEY,
    donor_id        INT             NOT NULL,
    amount          DECIMAL(12, 2)  NOT NULL,
    donation_date   DATE            NOT NULL,
    category_id     INT             NOT NULL,
    created_at      TIMESTAMP       DEFAULT CURRENT_TIMESTAMP,

    CONSTRAINT fk_donation_donor
        FOREIGN KEY (donor_id) REFERENCES donors(donor_id)
        ON DELETE CASCADE
        ON UPDATE CASCADE,

    CONSTRAINT fk_donation_category
        FOREIGN KEY (category_id) REFERENCES fund_categories(category_id)
        ON DELETE RESTRICT
        ON UPDATE CASCADE,

    CONSTRAINT chk_amount_positive CHECK (amount > 0),

    INDEX idx_donation_donor (donor_id),
    INDEX idx_donation_date (donation_date),
    INDEX idx_donation_category (category_id)
) ENGINE = InnoDB;

-- ---------------------------------------------------------------------
-- Convenience view: donation detail with donor + category names.
-- Used by the Analytics module to pull a flat dataset in one query.
-- ---------------------------------------------------------------------
CREATE OR REPLACE VIEW v_donation_report AS
SELECT
    d.donation_id,
    d.donor_id,
    dn.name              AS donor_name,
    dn.donor_type,
    d.amount,
    d.donation_date,
    fc.category_name
FROM donations d
JOIN donors dn          ON d.donor_id = dn.donor_id
JOIN fund_categories fc ON d.category_id = fc.category_id;

-- ---------------------------------------------------------------------
-- Sample seed data (optional - useful for demoing the analytics module)
-- ---------------------------------------------------------------------
INSERT INTO donors (name, donor_type, contact, registration_date) VALUES
    ('Ayesha Khan',        'Individual', 'ayesha.khan@example.com',   '2025-01-10'),
    ('Bilal Traders Ltd.', 'Corporate',  'contact@bilaltraders.com',  '2025-02-15'),
    ('Hamza Farooq',       'Individual', 'hamza.farooq@example.com',  '2025-03-01'),
    ('Noor Foundation',    'Corporate',  'info@noorfoundation.org',   '2025-01-20');

INSERT INTO donations (donor_id, amount, donation_date, category_id) VALUES
    (1, 5000.00,  '2026-01-05', 1),
    (2, 50000.00, '2026-01-18', 2),
    (1, 3000.00,  '2026-02-02', 1),
    (3, 1500.00,  '2026-02-20', 6),
    (4, 75000.00, '2026-03-01', 3),
    (2, 60000.00, '2026-03-15', 2),
    (3, 2000.00,  '2026-04-10', 6);

-- ============================================================================
--  Scénario Arduino (module Personnel) : contrôle d'entrée du personnel par carte RFID
--  À exécuter une seule fois, connecté en smartfire.
--  Ajoute à AGENT le numéro de la carte RFID de chaque agent (UNIQUE).
-- ============================================================================

ALTER TABLE AGENT ADD badge VARCHAR2(20) CONSTRAINT uq_agent_badge UNIQUE;

-- Cartes de démonstration (agent retrouvé par son CIN)
UPDATE AGENT SET badge = 'A1B2C3D4' WHERE cin = '10000025';  -- Youssef Dridi, disponible  -> entrée autorisée
UPDATE AGENT SET badge = '55667788' WHERE cin = '10000017';  -- Nour Jlassi, en repos       -> entrée + « Disponible »
UPDATE AGENT SET badge = '11223344' WHERE cin = '10000021';  -- Walid Ben Salah, en congé   -> entrée refusée

COMMIT;

-- Pour rejouer la démonstration (Nour de nouveau « En repos ») :
-- UPDATE AGENT SET disponibilite = 'En repos' WHERE cin = '10000017'; COMMIT;

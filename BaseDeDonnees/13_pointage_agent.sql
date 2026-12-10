-- ============================================================================
--  Scénario Arduino (module Personnel) : contrôle d'entrée du personnel
--  Table POINTAGE : chaque passage de carte RFID est enregistré dans la base
--  avec l'heure d'entrée, puis l'heure de sortie au passage suivant.
--  À exécuter une seule fois, connecté en smartfire (après 12_badge_rfid_agent.sql).
-- ============================================================================

CREATE TABLE POINTAGE (
    id_pointage   NUMBER(10)  CONSTRAINT pk_pointage PRIMARY KEY,
    id_agent      NUMBER(10)  NOT NULL
        CONSTRAINT fk_pointage_agent REFERENCES AGENT(id_agent) ON DELETE CASCADE,
    heure_entree  DATE        NOT NULL,
    heure_sortie  DATE,                       -- NULL = l'agent est encore dans la caserne
    CONSTRAINT ck_pointage_heures CHECK (heure_sortie IS NULL OR heure_sortie >= heure_entree)
);

-- Auto-incrément de id_pointage (séquence + trigger, comme les autres tables)
CREATE SEQUENCE seq_pointage_id START WITH 1 INCREMENT BY 1 NOCYCLE;

CREATE OR REPLACE TRIGGER trg_pointage_id
BEFORE INSERT ON POINTAGE
FOR EACH ROW
WHEN (NEW.id_pointage IS NULL)
BEGIN
    SELECT seq_pointage_id.NEXTVAL INTO :NEW.id_pointage FROM DUAL;
END;
/

COMMIT;

-- Pour voir les pointages :
-- SELECT a.nom, a.prenom, p.heure_entree, p.heure_sortie
-- FROM POINTAGE p JOIN AGENT a ON a.id_agent = p.id_agent ORDER BY p.heure_entree DESC;

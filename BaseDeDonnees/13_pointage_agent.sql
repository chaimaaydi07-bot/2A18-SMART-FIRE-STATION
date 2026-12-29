-- Scenario Arduino : module Personnel
-- Controle d'entree du personnel

CREATE TABLE POINTAGE (
    id_pointage NUMBER(10)
        CONSTRAINT pk_pointage PRIMARY KEY,

    id_agent NUMBER(10) NOT NULL
        CONSTRAINT fk_pointage_agent_v2
        REFERENCES AGENT(id_agent) ON DELETE CASCADE,

    heure_entree DATE NOT NULL,

    heure_sortie DATE,

    CONSTRAINT ck_pointage_heures
        CHECK (heure_sortie IS NULL
        OR heure_sortie >= heure_entree)
);

-- Auto-increment de id_pointage

CREATE SEQUENCE seq_pointage_id_v2
START WITH 1
INCREMENT BY 1
NOCYCLE;

CREATE OR REPLACE TRIGGER trg_pointage_id_v2
BEFORE INSERT ON POINTAGE
FOR EACH ROW
WHEN (NEW.id_pointage IS NULL)
BEGIN
    SELECT seq_pointage_id_v2.NEXTVAL
    INTO :NEW.id_pointage
    FROM DUAL;
END;
/

COMMIT;

-- Pour voir les pointages :
-- SELECT a.nom, a.prenom, p.heure_entree, p.heure_sortie
-- FROM POINTAGE p JOIN AGENT a
-- ON a.id_agent = p.id_agent
-- ORDER BY p.heure_entree DESC;
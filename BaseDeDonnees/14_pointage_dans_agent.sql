-- ============================================================================
--  Scénario Arduino (module Personnel) : contrôle d'entrée du personnel
--  Demande de l'encadrante : on garde seulement le DERNIER passage de chaque
--  agent (pas d'historique) -> deux colonnes dans AGENT, et la table POINTAGE
--  est supprimée.
--  À exécuter une seule fois, connecté en smartfire (après 12_badge_rfid_agent.sql).
-- ============================================================================

-- Dernière entrée et dernière sortie de la caserne
-- (derniere_sortie vide = l'agent est encore dans la caserne)
ALTER TABLE AGENT ADD (derniere_entree DATE, derniere_sortie DATE);

-- La table POINTAGE n'est plus utilisée
DROP TABLE POINTAGE CASCADE CONSTRAINTS;   -- supprime aussi son trigger
DROP SEQUENCE seq_pointage_id;

COMMIT;

-- Pour vérifier :
-- SELECT nom, prenom, badge,
--        TO_CHAR(derniere_entree, 'DD/MM/YYYY HH24:MI:SS') AS entree,
--        TO_CHAR(derniere_sortie, 'DD/MM/YYYY HH24:MI:SS') AS sortie
-- FROM AGENT WHERE badge IS NOT NULL;

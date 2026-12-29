-- ============================================================================
--  Scénario Arduino (module Personnel) : contrôle d'entrée du personnel
--  Demande de l'encadrante : pas d'historique des passages -> la table
--  POINTAGE (créée par 13_pointage_agent.sql) est supprimée.
--  La dernière entrée / sortie est la partie de Maram :
--  colonnes DATE_ENTREE / DATE_SORTIE (voir 15_dates_entree_sortie_agent.sql).
--  À exécuter une seule fois, connecté en smartfire.
-- ============================================================================

DROP TABLE POINTAGE CASCADE CONSTRAINTS;   -- supprime aussi son trigger
DROP SEQUENCE seq_pointage_id;

COMMIT;

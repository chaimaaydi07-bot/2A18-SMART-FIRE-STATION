-- Smart Fire Station | Maram | Derniere entree et derniere sortie par agent
-- SQL Developer : ouvrir ce fichier avec la connexion SMARTFIRE, puis F5.
-- Utiliser une session sans travail en attente. Oracle valide les transactions
-- en cours avant un ALTER TABLE. La table AGENT et BADGE doivent deja exister.
-- Ce script peut etre relance. Les dates existantes restent inchangees.
-- Le code Qt renseigne ces dates lors des passages RFID autorises.

SET SERVEROUTPUT ON

DECLARE
    v_table     NUMBER;
    v_badge     NUMBER;
    v_entree    VARCHAR2(128);
    v_sortie    VARCHAR2(128);
    v_null_sortie VARCHAR2(1);
BEGIN
    IF USER <> 'SMARTFIRE' OR SYS_CONTEXT('USERENV', 'CURRENT_SCHEMA') <> 'SMARTFIRE' THEN
        RAISE_APPLICATION_ERROR(-20001, 'Choisir la connexion du schema SMARTFIRE.');
    END IF;

    SELECT COUNT(*) INTO v_table FROM user_tables WHERE table_name = 'AGENT';
    IF v_table = 0 THEN
        RAISE_APPLICATION_ERROR(-20002, 'Table AGENT absente. Verifier la base du projet.');
    END IF;

    SELECT COUNT(CASE WHEN column_name = 'BADGE' THEN 1 END),
           MAX(CASE WHEN column_name = 'DATE_ENTREE' THEN data_type END),
           MAX(CASE WHEN column_name = 'DATE_SORTIE' THEN data_type END),
           MAX(CASE WHEN column_name = 'DATE_SORTIE' THEN nullable END)
      INTO v_badge, v_entree, v_sortie, v_null_sortie
      FROM user_tab_columns
     WHERE table_name = 'AGENT';

    IF v_badge = 0 THEN
        RAISE_APPLICATION_ERROR(-20003, 'BADGE absent. Verifier la configuration RFID avant de relancer.');
    END IF;
    IF (v_entree IS NOT NULL AND v_entree <> 'DATE')
       OR (v_sortie IS NOT NULL AND v_sortie <> 'DATE') THEN
        RAISE_APPLICATION_ERROR(-20004, 'Type inattendu pour les dates. Aucune modification.');
    END IF;
    IF v_null_sortie = 'N' THEN
        RAISE_APPLICATION_ERROR(-20005, 'DATE_SORTIE doit accepter NULL. Aucune modification.');
    END IF;

    IF v_entree IS NULL AND v_sortie IS NULL THEN
        EXECUTE IMMEDIATE 'ALTER TABLE AGENT ADD (DATE_ENTREE DATE, DATE_SORTIE DATE)';
        DBMS_OUTPUT.PUT_LINE('OK - DATE_ENTREE et DATE_SORTIE ajoutees.');
    ELSIF v_entree IS NULL THEN
        EXECUTE IMMEDIATE 'ALTER TABLE AGENT ADD (DATE_ENTREE DATE)';
        DBMS_OUTPUT.PUT_LINE('OK - DATE_ENTREE ajoutee.');
    ELSIF v_sortie IS NULL THEN
        EXECUTE IMMEDIATE 'ALTER TABLE AGENT ADD (DATE_SORTIE DATE)';
        DBMS_OUTPUT.PUT_LINE('OK - DATE_SORTIE ajoutee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('OK - Les deux colonnes existent deja. Aucune modification.');
    END IF;
END;
/

-- Deux lignes de type DATE sont attendues. DATE_SORTIE doit accepter NULL (Y).
SELECT column_name, data_type, nullable
  FROM user_tab_columns
 WHERE table_name = 'AGENT'
   AND column_name IN ('DATE_ENTREE', 'DATE_SORTIE')
 ORDER BY column_name;

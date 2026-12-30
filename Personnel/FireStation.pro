QT += widgets printsupport network sql charts

CONFIG += c++17

TARGET = FireStation

INCLUDEPATH += ../Incidents ../Equipements ../Vehicules ../Formations

# Dossier des sources : sert à trouver sms_config.ini (compte SMS, non poussé sur GitHub)
DEFINES += DOSSIER_SOURCES=\\\"$$shell_quote($$PWD)\\\"

SOURCES += \
    ../Equipements/equipement_extra.cpp \
    ../Vehicules/vehicules_statistiques.cpp \
    ../Vehicules/vehicules_arduino.cpp \
    ../Vehicules/vehicules_carte.cpp \
    ../Vehicules/vehicules_formulaire.cpp \
    ../Vehicules/vehicules_tableau.cpp \
    ../Vehicules/vehicules_maintenance.cpp \
    ../Vehicules/vehicules_view.cpp \
    connection.cpp \
    main.cpp \
    agent.cpp \
    smsgateway.cpp \
    firestation.cpp \
    logoanime.cpp \
    pageconnexion.cpp \
    ../Incidents/incidents.cpp \
    ../Vehicules/vehicules.cpp \
    ../Equipements/smart.cpp \
    ../Equipements/equipement.cpp

HEADERS += \
    ../Equipements/equipement_extra.h \
    ../Vehicules/vehicules_utils.h \
    agent.h \
    smsgateway.h \
    connection.h \
    firestation.h \
    logoanime.h \
    pageconnexion.h \
    ../Incidents/incidents.h \
    ../Vehicules/vehicules.h \
    ../Equipements/smart.h \
    ../Equipements/equipement.h

RESOURCES += \
    ressources.qrc \
    ../Incidents/images.qrc \
    ../Equipements/resources.qrc
SOURCES += ../Incidents/incident.cpp
HEADERS += ../Incidents/incident.h
SOURCES += ../Vehicules/vehiculerepository.cpp
HEADERS += ../Vehicules/vehiculerepository.h
HEADERS += ../Vehicules/cartevehicules.h

SOURCES += ../Formations/formation.cpp ../Formations/inscription.cpp ../Formations/formationswindow.cpp
HEADERS += ../Formations/formation.h ../Formations/inscription.h ../Formations/formationswindow.h
RESOURCES += ../Formations/formations_resources.qrc

QT += serialport
SOURCES += ../Incidents/arduino.cpp
HEADERS += ../Incidents/arduino.h
HEADERS += ../Incidents/incident_arduino_dispatch.h
SOURCES += passage.cpp
SOURCES += ../Vehicules/fichegardepdf.cpp
HEADERS += ../Vehicules/fichegardepdf.h

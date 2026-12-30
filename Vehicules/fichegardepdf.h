#ifndef FICHEGARDEPDF_H
#define FICHEGARDEPDF_H

#include "vehiculerepository.h"
#include <QDateTime>

bool ecrireFicheGardePdf(const QString &chemin, const QVector<VehiculeRecord> &flotte,
                        const QDateTime &dateExport, QString &erreur);
bool ecrireFicheMaintenancePdf(const QString &chemin, const VehiculeRecord &vehicule,
                              const QDateTime &dateExport, QString &erreur);

#endif

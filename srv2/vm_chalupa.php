<?php
// Chalupa -> VictoriaMetrics: radky z chalupa2.db za casovy rozsah podle registru v tinyha/srv/config.json.
// Pouziva up.php (nova davka) i import_vm.php (cela historie). Cas = cas mereni ze zarizeni (dt).
// Pravidla platnosti prevzata z drivejsiho rrd_update.sh (RRD chalupy zruseno 2026-11-19).

require_once(__DIR__ . '/../../tinyha/srv/vm.php');
require_once(__DIR__ . '/dewpoint.php');

function chalupa_vm_lines($db, $since, $until = PHP_INT_MAX) {
    $lines = array();
    $itp = vm_metrics('chalupa_itp');
    $range = array(':since' => $since, ':until' => $until);

    // IT+ cidla podle sensor_alias (stejne jako view itp_loznice atd.), t == 0 && h == 0 je neplatne
    $byDt = array();
    $stmt = $db->prepare("SELECT itp.dt, sa.alias_name AS alias, itp.temp, itp.hygro, itp.lowbatt FROM itp " .
        "JOIN sensor_alias sa ON itp.itp = sa.sensor_id AND itp.dt >= sa.valid_from AND (sa.valid_to IS NULL OR itp.dt < sa.valid_to) " .
        "WHERE itp.dt >= :since AND itp.dt < :until");
    $stmt->execute($range);
    while ($r = $stmt->fetch(PDO::FETCH_ASSOC)) {
        if ($r['temp'] == 0 && $r['hygro'] == 0) continue;
        $byDt[$r['dt']][$r['alias']] = $r;
        foreach ($itp as $m) {
            if ($m['alias'] === $r['alias']) $lines[] = vm_line($m, (float)$r[$m['param']], $r['dt'] * 1000);
        }
    }

    // rosny bod: uvnitr z prumeru loznice/kuchyn/cimerka, venku z venkovniho cidla
    $calc = array();
    foreach (vm_metrics('chalupa_calc') as $m) $calc[$m['param']] = $m;
    foreach ($byDt as $dt => $rows) {
        $t = array(); $h = array();
        foreach (array('loznice', 'kuchyn', 'cimerka') as $a) {
            if (isset($rows[$a])) { $t[] = $rows[$a]['temp']; $h[] = $rows[$a]['hygro']; }
        }
        if (count($h) > 0 && isset($calc['dew_in'])) {
            $d = dewPoint(array_sum($h) / count($h), array_sum($t) / count($t));
            if (is_numeric($d)) $lines[] = vm_line($calc['dew_in'], $d, $dt * 1000);
        }
        if (isset($rows['venkovni']) && isset($calc['dew_out'])) {
            $d = dewPoint($rows['venkovni']['hygro'], $rows['venkovni']['temp']);
            if (is_numeric($d)) $lines[] = vm_line($calc['dew_out'], $d, $dt * 1000);
        }
    }

    // studna: cidlo IT+ 1 (view itp_studna), level 0 a pump_time 0/106 jsou neplatne
    $stmt = $db->prepare("SELECT dt, cast(temp*10 as int) AS level, hygro AS pump_time FROM itp WHERE itp = 1 AND dt >= :since AND dt < :until");
    $stmt->execute($range);
    while ($r = $stmt->fetch(PDO::FETCH_ASSOC)) {
        foreach ($itp as $m) {
            if ($m['alias'] !== 'studna') continue;
            $v = $r[$m['param']];
            if ($v == 0 || ($m['param'] == 'pump_time' && $v == 106)) continue;
            $lines[] = vm_line($m, (float)$v, $r['dt'] * 1000);
        }
    }

    // ADC: NTC, akumulator, vystupy (bity)
    $adc = vm_metrics('chalupa_adc');
    $stmt = $db->prepare("SELECT dt, text, tint, vbatt, outputs FROM adc WHERE dt >= :since AND dt < :until");
    $stmt->execute($range);
    while ($r = $stmt->fetch(PDO::FETCH_ASSOC)) {
        foreach ($adc as $m) {
            $v = $r[$m['param']];
            if (isset($m['bit'])) $v = ((int)$v >> ($m['bit'] - 1)) & 1;
            $lines[] = vm_line($m, (float)$v, $r['dt'] * 1000);
        }
    }

    // statistiky uploadu (cas prijeti davky)
    $st = vm_metrics('chalupa_stats');
    $stmt = $db->prepare("SELECT * FROM stats WHERE dt >= :since AND dt < :until");
    $stmt->execute($range);
    while ($r = $stmt->fetch(PDO::FETCH_ASSOC)) {
        foreach ($st as $m) {
            if (is_numeric($r[$m['param']])) $lines[] = vm_line($m, (float)$r[$m['param']], $r['dt'] * 1000);
        }
    }

    return $lines;
}
?>

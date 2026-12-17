#!/usr/bin/php
<?php
// Jednorazovy import cele historie chalupy ze SQLite do VictoriaMetrics (krok 4).
// Lze spoustet opakovane, VM vzorky se stejnym casem slouci (-dedup.minScrapeInterval).
// Pouziti: import_vm.php [--dry-run]

if (php_sapi_name() !== 'cli') exit("jen z prikazove radky\n");
require_once(__DIR__ . '/vm_chalupa.php');

$dry = in_array('--dry-run', $argv);
$config = vm_config();
$db = new PDO('sqlite:' . $config['chalupa']['db']);
$db->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);

$from = (int)$db->query("SELECT min(dt) FROM adc")->fetchColumn();
$to = time() + 86400;
$chunk = 30 * 86400;
$total = 0;
for ($t = $from; $t < $to; $t += $chunk) {
    $lines = chalupa_vm_lines($db, $t, $t + $chunk);
    $total += count($lines);
    printf("%s  %6d radku\n", date('Y-m-d', $t), count($lines));
    if (!$dry && !vm_write($lines, 60)) {
        fwrite(STDERR, "CHYBA zapisu, konec\n");
        exit(1);
    }
}
if (!$dry) file_get_contents($config['vm_url'] . '/internal/resetRollupResultCache');
printf("Celkem %d radku%s\n", $total, $dry ? ' (dry-run, nic nezapsano)' : '');
?>

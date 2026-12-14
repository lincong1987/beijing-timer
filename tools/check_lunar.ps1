$c = [System.Globalization.ChineseLunisolarCalendar]::new()
foreach ($d in @('2025-07-20','2025-07-24','2025-07-25','2025-07-26','2025-08-22','2025-08-23')) {
    $dt = [datetime]$d
    $y = $c.GetYear($dt); $m = $c.GetMonth($dt); $day = $c.GetDayOfMonth($dt); $leap = $c.GetLeapMonth($y)
    '{0} -> 农历年={1} 月序={2} 日={3} 闰月位置={4}' -f $d, $y, $m, $day, $leap
}

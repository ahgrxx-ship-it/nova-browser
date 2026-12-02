param([Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
function Measure-Tree([string]$Path) {
    $bytes=0L; $files=0L; $skipped=0L
    $queue=[Collections.Generic.Stack[string]]::new(); $queue.Push($Path)
    while($queue.Count) {
        foreach($item in Get-ChildItem -LiteralPath $queue.Pop() -Force -ErrorAction SilentlyContinue) {
            if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){$skipped++;continue}
            if($item.PSIsContainer){$queue.Push($item.FullName)}else{$bytes+=$item.Length;$files++}
        }
    }
    @{bytes=$bytes; files=$files; reparsePointsSkipped=$skipped}
}
$desktop=[Environment]::GetFolderPath('Desktop')
$paths=@(Get-ChildItem -LiteralPath $desktop -Directory | Where-Object Name -Match '^(NORT(?:-|$)|nova-browser$)' | ForEach-Object FullName)
$work=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Codex/2026-11-17/hol/work'
if(Test-Path -LiteralPath $work){$paths+=$work}
$records=foreach($path in $paths) {
    $entry=[ordered]@{path=$path; measured=Measure-Tree $path; repository=$false}
    if(Test-Path -LiteralPath (Join-Path $path '.git')) {
        $entry.repository=$true
        $entry.branch=(& git -C $path branch --show-current) -join ''
        $entry.commit=(& git -C $path rev-parse HEAD) -join ''
        $entry.status=@(& git -C $path status --porcelain --untracked-files=normal)
        $entry.localBranches=@(& git -C $path branch --format='%(refname:short) %(objectname) %(upstream:track)')
        $entry.stashes=@(& git -C $path stash list --format='%gd %h')
        $entry.worktrees=@(& git -C $path worktree list --porcelain)
        $entry.remoteNames=@(& git -C $path remote)
    }
    [pscustomobject]$entry
}
if(Test-Path -LiteralPath $Output){throw 'Use a new report filename; existing evidence is preserved.'}
$records | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $Output -Encoding utf8
$records | ForEach-Object { [pscustomobject]@{path=$_.path;GiB=[math]::Round($_.measured.bytes/1GB,3);branch=$_.branch;dirty=@($_.status).Count;stashes=@($_.stashes).Count} } | Format-Table -AutoSize

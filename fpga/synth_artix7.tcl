# Out-of-context synthesis/implementation flow for TileVeil on Artix-7.
# Environment:
#   TILEVEIL_TOP        top module (default tileveil_top)
#   TILEVEIL_PART       FPGA part (default xc7a35tcsg324-1)
#   TILEVEIL_CLOCK_NS   clock period in ns (default 6.734 = 148.5 MHz)
#   TILEVEIL_IMPLEMENT  1 => run opt_design/place_design/route_design too
#   TILEVEIL_OUT        output directory (default build/vivado_artix7)

set root [pwd]
if {![info exists ::env(TILEVEIL_TOP)]} { set top tileveil_top } else { set top $::env(TILEVEIL_TOP) }
if {![info exists ::env(TILEVEIL_PART)]} { set part xc7a35tcsg324-1 } else { set part $::env(TILEVEIL_PART) }
if {![info exists ::env(TILEVEIL_CLOCK_NS)]} { set clk_ns 6.734 } else { set clk_ns $::env(TILEVEIL_CLOCK_NS) }
if {![info exists ::env(TILEVEIL_IMPLEMENT)]} { set implement 0 } else { set implement $::env(TILEVEIL_IMPLEMENT) }
if {![info exists ::env(TILEVEIL_OUT)]} { set out [file join $root build vivado_artix7] } else { set out $::env(TILEVEIL_OUT) }
file mkdir $out

set files [list \
  $root/rtl/cheby/gen/tileveil_regs.v \
  $root/rtl/tileveil_aperture.v \
  $root/rtl/tileveil_ram_sdp.v \
  $root/rtl/tileveil_pattern_ram.v \
  $root/rtl/tileveil_stream_out.v \
  $root/rtl/tileveil_core.v \
  $root/rtl/tileveil_top.v \
  $root/rtl/tileveil_vga_bridge.v \
  $root/rtl/tileveil_vga_top.v]

create_project -in_memory -part $part [file join $out tileveil_proj]
read_verilog $files
set xdc [file join $root fpga artix7_200mhz.xdc]
if {$clk_ns != 5.000} {
  set tmp [file join $out clock.xdc]
  set fh [open $tmp w]
  puts $fh "create_clock -name aclk -period $clk_ns \[get_ports aclk\]"
  close $fh
  set xdc $tmp
}
read_xdc $xdc

synth_design -top $top -part $part -mode out_of_context -flatten_hierarchy rebuilt
report_utilization -file [file join $out utilization_synth.rpt]
report_utilization -hierarchical -file [file join $out utilization_synth_hier.rpt]
report_ram_utilization -file [file join $out ram_utilization.rpt]
report_timing_summary -file [file join $out timing_synth.rpt] -max_paths 5
report_timing -file [file join $out timing_synth_paths.rpt] -max_paths 5

set timing_rpt [report_timing_summary -return_string -no_header -max_paths 1]
set wns "NA"
if {[regexp {WNS\(ns\)\s+TNS\(ns\)} $timing_rpt]} {
  set lines [split $timing_rpt "\n"]
  foreach line $lines {
    if {[regexp {\-?\d+\.\d+\s+\-?\d+\.\d+\s+\d+\s+\d+} $line]} {
      set wns [lindex [regexp -inline {\-?\d+\.\d+} $line] 0]
      break
    }
  }
}
puts "SYNTH_TIMING_WNS=$wns"

if {$implement} {
  opt_design
  report_utilization -file [file join $out utilization_postopt.rpt]
  report_utilization -hierarchical -file [file join $out utilization_postopt_hier.rpt]
  place_design
  route_design
  report_utilization -file [file join $out utilization_routed.rpt]
  report_utilization -hierarchical -file [file join $out utilization_routed_hier.rpt]
  report_timing_summary -file [file join $out timing_routed.rpt] -max_paths 5
  report_timing -file [file join $out timing_routed_paths.rpt] -max_paths 5
  set timing_rpt [report_timing_summary -return_string -no_header -max_paths 1]
  set rwns "NA"
  foreach line [split $timing_rpt "\n"] {
    if {[regexp {\-?\d+\.\d+\s+\-?\d+\.\d+\s+\d+\s+\d+} $line]} {
      set rwns [lindex [regexp -inline {\-?[\d\.]+} $line] 0]
      break
    }
  }
  puts "ROUTED_TIMING_WNS=$rwns"
}
puts "FLOW_DONE"

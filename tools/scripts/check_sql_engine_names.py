#!/usr/bin/env python3
#
# This MobilityDB code is provided under The PostgreSQL License.
# Copyright (c) 2016-2026, Université libre de Bruxelles and MobilityDB
# contributors
#
# MobilityDB includes portions of PostGIS version 3 source code released
# under the GNU General Public License (GPLv2 or later).
# Copyright (c) 2001-2026, PostGIS contributors
#
# Permission to use, copy, modify, and distribute this software and its
# documentation for any purpose, without fee, and without a written
# agreement is hereby granted, provided that the above copyright notice and
# this paragraph and the following two paragraphs appear in all copies.
#
# IN NO EVENT SHALL UNIVERSITE LIBRE DE BRUXELLES BE LIABLE TO ANY PARTY FOR
# DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, INCLUDING
# LOST PROFITS, ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION,
# EVEN IF UNIVERSITE LIBRE DE BRUXELLES HAS BEEN ADVISED OF THE POSSIBILITY
# OF SUCH DAMAGE.
#
# UNIVERSITE LIBRE DE BRUXELLES SPECIFICALLY DISCLAIMS ANY WARRANTIES,
# INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
# AND FITNESS FOR A PARTICULAR PURPOSE. THE SOFTWARE PROVIDED HEREUNDER IS ON
# AN "AS IS" BASIS, AND UNIVERSITE LIBRE DE BRUXELLES HAS NO OBLIGATIONS TO
# PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
#

"""Check that every SQL name a binding registers is free in its engine.

Why
---
DuckDB, Spark and Flink register the functions of MobilityDB under the names
the catalog states: the PostgreSQL name of the function, or the name its
wrapper states by @altsqlfn where an engine owns the PostgreSQL one. An engine
owns a name when its parser refuses it as the name of a function, or when the
name is one of its built-in functions: Spark replaces its own function in the
SparkSession, Flink keeps its built-in. A name an engine owns can be called
there only quoted, which chapter 18 of the manual excludes, as
check_param_keywords.py excludes a parameter a binding language must escape.

The check therefore states two things. A SQL name an engine owns is declared
only by wrappers that state an @altsqlfn name, and every @altsqlfn name is
free in Spark and Flink, the engines that take it. PostgreSQL is the engine
that declares the names, so its parser has accepted each of them.

Scope
-----
A wrapper reaches a binding through the MEOS function whose @csqlfn names it,
so a wrapper no @csqlfn names (the cast to PostgreSQL's range type, the
constructor of its path type) is registered by no binding and stays out.

The tables
----------
Each table is measured with the engine itself, at the version the bindings
build against, never read off a keyword page of its manual, which lists words
the parser accepts as function names (Flink's lists maxvalue and scale).
  * Flink 2.1.3: the words of its reserved keyword list that FlinkSqlParserImpl,
    under FlinkSqlConformance.DEFAULT and Lex.JAVA, refuses in
    `SELECT <name>(x) FROM t`, and the names of BuiltInFunctionDefinitions and
    FlinkSqlOperatorTable.
  * Spark 4.0.1: the names of FunctionRegistry.builtin. Its parser, at its
    default configuration, ANSI mode included, refuses none of its keywords as
    a function name.
  * DuckDB 1.5.6: the words of duckdb_keywords() that its parser refuses in
    `SELECT <name>(1)`, and unnest, which its binder owns. DuckDB overloads its
    other built-in functions by argument type.
Names are compared without case, as Spark, Flink and DuckDB resolve them.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_sqlfn_names as sqlfn  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent.parent

FLINK_REFUSED = frozenset((
  "allocate allow alter and any are array as asensitive asymmetric at "
  "atomic authorization begin between bigint binary bit blob boolean both "
  "by bytes call called cascaded case cast character check clob close "
  "collate column commit condition connect constraint contains convert corr "
  "corresponding create cross cube current current_catalog "
  "current_default_transform_group current_path current_role current_schema "
  "current_transform_group_for_type current_user cursor cycle day "
  "deallocate dec decimal declare default delete deref describe "
  "deterministic disallow disconnect double drop dynamic each else end "
  "equals escape except exec execute explain extend external extract false "
  "fetch filter float for foreign free from full function get global grant "
  "group hash having hold identity import in indicator inner inout "
  "insensitive insert int integer intersect interval into is join language "
  "large lateral leading like limit local map match member merge method "
  "modifies module modules multiset national natural nchar nclob new no "
  "none normalize null numeric of offset old on only open or order out "
  "outer over overlaps overlay parameter partition position precision "
  "prepare primary procedure range raw reads real recursive ref references "
  "referencing regr_avgx regr_avgy regr_intercept regr_r2 regr_slope "
  "regr_sxy release reset result return returns revoke rollback rollup rows "
  "savepoint scope scroll search select sensitive session_user set similar "
  "smallint specific specifictype sql sqlexception sqlstate sqlwarning "
  "start statement static string submultiset substring symmetric system "
  "system_user table tablesample then timestampadd timestampdiff "
  "timezone_hour timezone_minute tinyint to trailing translation treat "
  "trigger true uescape union unknown unnest update upsert using value "
  "values varbinary varchar varying when whenever where width_bucket window "
  "with within without "
  ).split())

FLINK_BUILTINS = frozenset((
  "abs acos agg_decimal_minus agg_decimal_plus and approx_count_distinct "
  "array array_agg array_append array_concat array_contains array_distinct "
  "array_except array_intersect array_join array_max array_min "
  "array_position array_prepend array_remove array_reverse array_slice "
  "array_sort array_union as asc ascii asin assignment at atan atan2 "
  "auxiliary_group avg between bin btrim cardinality case cast ceil "
  "char_length character_length charlength chr classifier coalesce collect "
  "concat concat_ws convert_tz converttz cos cosh cot count cume_dist "
  "cumulate current_database current_date current_row_timestamp "
  "current_time current_timestamp current_watermark currentdatabase "
  "currentdate currentrowtimestamp currenttime currenttimestamp date_format "
  "dateformat dayofmonth dayofweek dayofyear decode default degrees "
  "dense_rank desc descriptor distinct divide dot e element elt encode end "
  "endswith equals except exists exp extract final first first_value "
  "flatten floor from_base64 from_unixtime frombase64 fromunixtime get "
  "greaterthan greaterthanorequal greatest group_id grouping grouping_id "
  "hash_code hex hive_agg_decimal_plus hop hop_end hop_proctime hop_rowtime "
  "hop_start hour if ifnull ifthenelse in initcap instr intersect is_alpha "
  "is_decimal is_digit is_json isfalse isnotfalse isnotnull isnottrue "
  "isnull istrue item json json_array json_arrayagg_absent_on_null "
  "json_arrayagg_null_on_null json_exists json_object "
  "json_objectagg_absent_on_null json_objectagg_null_on_null json_query "
  "json_quote json_string json_unquote json_value lag last last_value lead "
  "least left lessthan lessthanorequal like listagg ln localtime "
  "localtimestamp locate log log10 log2 lower lowercase lpad ltrim map "
  "map_entries map_from_arrays map_keys map_union map_values match_proctime "
  "match_rowtime max md5 min minus minusprefix minute ml_evaluate "
  "ml_predict mod month multiset next not notbetween notequals now ntile "
  "nullif or over overlaps overlay parse_json parse_url parseurl "
  "percent_rank percentile pi plus position power prev print printf "
  "proctime proctime_materialize quarter radians rand rand_integer "
  "randinteger rangeto rank regexp regexp_count regexp_extract "
  "regexp_extract_all regexp_instr regexp_replace regexp_substr "
  "regexpextract regexpreplace reinterpret reinterpretcast repeat replace "
  "reverse right round row row_number rowtime rpad rtrim running search "
  "second session session_end session_proctime session_rowtime "
  "session_start sha1 sha2 sha224 sha256 sha384 sha512 sign similar sin "
  "single_value sinh source_watermark split split_index splitindex sqrt "
  "start startswith stddev stddev_pop stddev_samp stddevpop stddevsamp "
  "str_to_map streamrecord_timestamp streamrecordtimestamp strtomap substr "
  "substring sum sum0 tan tanh temporaloverlaps times timestampadd "
  "timestampdiff to_base64 to_date to_timestamp to_timestamp_ltz tobase64 "
  "todate totimestamp translate3 trim truncate try_cast try_parse_json "
  "tumble tumble_end tumble_proctime tumble_rowtime tumble_start typeof "
  "unhex union unix_timestamp unixtimestamp upper uppercase url_decode "
  "url_encode uuid var_pop var_samp variance varpop varsamp week "
  "withcolumns withoutcolumns year "
  ).split())

SPARK_BUILTINS = frozenset((
  "abs acos acosh add_months aes_decrypt aes_encrypt aggregate and any "
  "any_value approx_count_distinct approx_percentile array array_agg "
  "array_append array_compact array_contains array_distinct array_except "
  "array_insert array_intersect array_join array_max array_min "
  "array_position array_prepend array_remove array_repeat array_size "
  "array_sort array_union arrays_overlap arrays_zip ascii asin asinh "
  "assert_true atan atan2 atanh avg base64 between bigint bin binary "
  "bit_and bit_count bit_get bit_length bit_or bit_xor bitmap_bit_position "
  "bitmap_bucket_number bitmap_construct_agg bitmap_count bitmap_or_agg "
  "bool_and bool_or boolean bround btrim cardinality cast cbrt ceil ceiling "
  "char char_length character_length chr coalesce collate collation "
  "collect_list collect_set concat concat_ws contains conv convert_timezone "
  "corr cos cosh cot count count_if count_min_sketch covar_pop covar_samp "
  "crc32 csc cume_dist curdate current_catalog current_database "
  "current_date current_schema current_timestamp current_timezone "
  "current_user date date_add date_diff date_format date_from_unix_date "
  "date_part date_sub date_trunc dateadd datediff datepart day dayname "
  "dayofmonth dayofweek dayofyear decimal decode degrees dense_rank div "
  "double e element_at elt encode endswith equal_null every exists exp "
  "explode explode_outer expm1 extract factorial filter find_in_set first "
  "first_value flatten float floor forall format_number format_string "
  "from_avro from_csv from_json from_protobuf from_unixtime "
  "from_utc_timestamp from_xml get get_json_object getbit greatest grouping "
  "grouping_id hash hex histogram_numeric hll_sketch_agg "
  "hll_sketch_estimate hll_union hll_union_agg hour hypot if ifnull ilike "
  "in initcap inline inline_outer input_file_block_length "
  "input_file_block_start input_file_name instr int is_valid_utf8 "
  "is_variant_null isnan isnotnull isnull java_method json_array_length "
  "json_object_keys json_tuple kurtosis lag last last_day last_value lcase "
  "lead least left len length levenshtein like listagg ln localtimestamp "
  "locate log log10 log1p log2 lower lpad ltrim luhn_check make_date "
  "make_dt_interval make_interval make_timestamp make_timestamp_ltz "
  "make_timestamp_ntz make_valid_utf8 make_ym_interval map map_concat "
  "map_contains_key map_entries map_filter map_from_arrays map_from_entries "
  "map_keys map_values map_zip_with mask max max_by md5 mean median min "
  "min_by minute mod mode monotonically_increasing_id month monthname "
  "months_between named_struct nanvl negative next_day not now nth_value "
  "ntile nullif nullifzero nvl nvl2 octet_length or overlay parse_json "
  "parse_url percent_rank percentile percentile_approx percentile_cont "
  "percentile_disc pi pmod posexplode posexplode_outer position positive "
  "pow power printf quarter radians raise_error rand randn random randstr "
  "rank reduce reflect regexp regexp_count regexp_extract "
  "regexp_extract_all regexp_instr regexp_like regexp_replace regexp_substr "
  "regr_avgx regr_avgy regr_count regr_intercept regr_r2 regr_slope "
  "regr_sxx regr_sxy regr_syy repeat replace reverse right rint rlike round "
  "row_number rpad rtrim schema_of_avro schema_of_csv schema_of_json "
  "schema_of_variant schema_of_variant_agg schema_of_xml sec second "
  "sentences sequence session_user session_window sha sha1 sha2 shiftleft "
  "shiftright shiftrightunsigned shuffle sign signum sin sinh size skewness "
  "slice smallint some sort_array soundex space spark_partition_id split "
  "split_part sqrt stack startswith std stddev stddev_pop stddev_samp "
  "str_to_map string string_agg struct substr substring substring_index sum "
  "tan tanh timestamp timestamp_micros timestamp_millis timestamp_seconds "
  "tinyint to_avro to_binary to_char to_csv to_date to_json to_number "
  "to_protobuf to_timestamp to_timestamp_ltz to_timestamp_ntz "
  "to_unix_timestamp to_utc_timestamp to_varchar to_variant_object to_xml "
  "transform transform_keys transform_values translate trim trunc try_add "
  "try_aes_decrypt try_avg try_divide try_element_at try_make_interval "
  "try_make_timestamp try_make_timestamp_ltz try_make_timestamp_ntz try_mod "
  "try_multiply try_parse_json try_parse_url try_reflect try_subtract "
  "try_sum try_to_binary try_to_number try_to_timestamp try_url_decode "
  "try_validate_utf8 try_variant_get typeof ucase unbase64 unhex uniform "
  "unix_date unix_micros unix_millis unix_seconds unix_timestamp upper "
  "url_decode url_encode user uuid validate_utf8 var_pop var_samp variance "
  "variant_get version weekday weekofyear when width_bucket window "
  "window_time xpath xpath_boolean xpath_double xpath_float xpath_int "
  "xpath_long xpath_number xpath_short xpath_string xxhash64 year "
  "zeroifnull zip_with "
  ).split())

DUCKDB_REFUSED = frozenset((
  "analyse analyze and anti any array as asc asymmetric between bigint bit "
  "boolean both by case cast char character check collate column constraint "
  "create dec decimal default deferrable desc describe do else end except "
  "exists extract false fetch float for foreign from group having if in "
  "initially inout int integer intersect into lambda lateral leading limit "
  "national nchar none null nullif numeric offset on only operator or order "
  "out overlay pivot pivot_longer pivot_wider placing position precision "
  "primary qualify real references returning select semi setof show "
  "smallint some summarize symmetric table then time timestamp to trailing "
  "treat true try_cast union unique unpivot using values varchar variadic "
  "when where window with xmlattributes xmlconcat xmlelement xmlexists "
  "xmlforest xmlnamespaces xmlparse xmlpi xmlroot xmlserialize xmltable "
  ).split())

DUCKDB_BINDER = frozenset({"unnest"})

ENGINES = {
  "DuckDB": DUCKDB_REFUSED | DUCKDB_BINDER,
  "Spark": SPARK_BUILTINS,
  "Flink": FLINK_REFUSED | FLINK_BUILTINS,
}

# The engines that register a function under its @altsqlfn name.
ALT_ENGINES = ("Spark", "Flink")

ALTSQLFN = re.compile(r"@altsqlfn\s+([^@]*)")
CSQLFN = re.compile(r"@csqlfn\s+([^@]*)")
WRAPPER_REF = re.compile(r"#(\w+)\(\)")


def alt_names(root: Path) -> dict[str, list[str]]:
  """Map each wrapper to the @altsqlfn names it states"""
  alts = {}
  for path in sorted((root / "mobilitydb/src").rglob("*.c")):
    for m in sqlfn.WRAPPER.finditer(path.read_text(encoding="utf-8")):
      tag = ALTSQLFN.search(m.group(2))
      if tag:
        alts[m.group(1)] = sqlfn.TAG_NAME.findall(tag.group(1).split("*/")[0])
  return alts


def reached(root: Path) -> set[str]:
  """Return the wrappers a MEOS function names by @csqlfn"""
  found = set()
  for path in sorted((root / "meos/src").rglob("*.c")):
    for tag in CSQLFN.findall(path.read_text(encoding="utf-8")):
      found |= set(WRAPPER_REF.findall(tag))
  return found


def collect(root: Path) -> list[str]:
  """Return one line per SQL name an engine owns that a binding registers"""
  alts = alt_names(root)
  bound = reached(root)
  by_name = {}
  for sym, names in sqlfn.sql_names().items():
    if sym in bound:
      for name in names:
        by_name.setdefault(name, set()).add(sym)
  found = []
  for name in sorted(by_name, key=str.lower):
    engines = [e for e, owned in ENGINES.items() if name.lower() in owned]
    bare = sorted(s for s in by_name[name] if s not in alts)
    if engines and bare:
      found.append(f"`{name}` is owned by {' and '.join(engines)}; "
        f"no @altsqlfn on {', '.join(bare)}")
  for sym in sorted(alts):
    for alt in alts[sym]:
      engines = [e for e in ALT_ENGINES if alt.lower() in ENGINES[e]]
      if engines:
        found.append(f"@altsqlfn `{alt}` on {sym} is owned by "
          f"{' and '.join(engines)}")
  return found


def main() -> int:
  found = collect(REPO_ROOT)
  if found:
    print("A SQL name a binding registers is owned by its engine, which "
      "can call it only quoted; state a free name by @altsqlfn on the "
      "wrapper, by the rule of chapter 18:\n")
    for line in found:
      print("  " + line)
    return 1
  print("sql-engine-names: clean (every SQL name a binding registers is free "
    "in DuckDB, Spark and Flink).")
  return 0


if __name__ == "__main__":
  sys.exit(main())

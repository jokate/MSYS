# 에디터에서 돌린다: 콘솔에 py "<프로젝트>/Source/GenerateGameplayTags.py"
# 상태 목록은 개발자 설정의 입력 상태 정의 표에서 행 이름과 분류(CategoryNames)로 받는다.
import re
from pathlib import Path

import unreal

source_dir = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Source"
tag_cpp_file = source_dir / "MNYS/Private/General/YSInputGameplayTags.cpp"
out_h = source_dir / "MNYS/Public/General/YSGeneratedGameplayTags.h"
out_cpp = source_dir / "MNYS/Private/General/YSGeneratedGameplayTags.cpp"

# 실행 코드(UYSDeveloperSettings::GetInputStateTable)와 같은 표를 읽는다.
settings = unreal.get_default_object(unreal.load_class(None, "/Script/MNYS.YSDeveloperSettings"))
table = settings.get_editor_property("InputStateTable")
if table is None:
    raise RuntimeError("개발자 설정의 입력 상태 정의 표가 비었거나 읽히지 않습니다.")

row_names = [str(name) for name in unreal.DataTableFunctionLibrary.get_data_table_row_names(table)]
has_state_tags = unreal.DataTableFunctionLibrary.get_data_table_column_as_string(table, "bHasStateInputTags")
if len(row_names) == 0 or len(has_state_tags) != len(row_names):
    raise RuntimeError(f"{table.get_path_name()} 에서 행 또는 '상태 이름 태그' 칸을 읽지 못했습니다.")

# 켠 행 이름 다음에 분류를 붙인다. 분류는 여러 상태를 한 태그로 묶어 "어느 상태에서든" 을 표현한다.
scopes = [name for name, has_tags in zip(row_names, has_state_tags) if has_tags == "True"]
for categories in unreal.DataTableFunctionLibrary.get_data_table_column_as_string(table, "CategoryNames"):
    for category in re.findall(r'"([^"]+)"', categories):
        if category not in scopes:
            scopes.append(category)

# UE_DEFINE_GAMEPLAY_TAG(InputAttack, "Input.Attack") 추출
tag_cpp_text = tag_cpp_file.read_text(encoding="utf-8-sig")
input_tags = re.findall(
    r"UE_DEFINE_GAMEPLAY_TAG\s*\(\s*(\w+)\s*,\s*\"([^\"]+)\"\s*\)",
    tag_cpp_text
)

input_tags = [
    (var_name, tag_name)
    for var_name, tag_name in input_tags
    if tag_name.startswith("Input.")
]

if len(scopes) == 0 or len(input_tags) == 0:
    raise RuntimeError(f"상태 {len(scopes)}개 · 입력 {len(input_tags)}개 — 빈 파일을 쓰지 않습니다.")


def make_var_name(state_name, input_var_name):
    # Attack + InputAttack = AttackInputAttack
    return f"{state_name}{input_var_name}"

header = """#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"

namespace YSTags
{
"""

for state in scopes:
    for input_var, input_tag in input_tags:
        var_name = make_var_name(state, input_var)
        header += f"\tUE_DECLARE_GAMEPLAY_TAG_EXTERN({var_name});\n"

header += """}
"""

cpp = """#include "General/YSGeneratedGameplayTags.h"

namespace YSTags
{
"""

for state in scopes:
    for input_var, input_tag in input_tags:
        var_name = make_var_name(state, input_var)
        tag_name = f"{state}.{input_tag}"
        cpp += f'\tUE_DEFINE_GAMEPLAY_TAG({var_name}, "{tag_name}");\n'

cpp += """}
"""

for path, text in ((out_h, header), (out_cpp, cpp)):
    with open(path, "w", encoding="utf-8", newline="\r\n") as file:
        file.write(text)

unreal.log(f"Generated: {out_h} ({len(scopes)} scopes x {len(input_tags)} inputs)")
unreal.log(f"Generated: {out_cpp}")

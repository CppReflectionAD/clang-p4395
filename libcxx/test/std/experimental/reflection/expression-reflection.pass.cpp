//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20
// ADDITIONAL_COMPILE_FLAGS: -freflection

// <experimental/reflection>
//
// [reflection]

// Tests for ^^{ expr } expression reflection

#include <meta>

using namespace std::meta;

// Basic: ^^{ expr } produces a reflection
static_assert(is_expression(^^{ 1 + 2 }));
static_assert(!is_expression(^^int));

// Expression classification predicates
static_assert(is_literal(^^{ 42 }));
static_assert(is_literal(^^{ 3.14 }));
static_assert(!is_operator_expression(^^{ 42 }));

namespace test_decl_ref {
  int x = 0;
  static_assert(is_id_expression(^^{ x }));
  static_assert(!is_literal(^^{ x }));
}

namespace test_binary_op {
  int a = 1, b = 2;
  static_assert(is_operator_expression(^^{ a + b }) &&
                operands_of(^^{ a + b }).size() == 2);
  static_assert(is_operator_expression(^^{ a * b }) &&
                operands_of(^^{ a * b }).size() == 2);
  static_assert(!(is_operator_expression(^^{ a + b }) &&
                  operands_of(^^{ a + b }).size() == 1));
}

namespace test_unary_op {
  int x = 1;
  static_assert(is_operator_expression(^^{ -x }) &&
                operands_of(^^{ -x }).size() == 1);
  static_assert(!(is_operator_expression(^^{ -x }) &&
                  operands_of(^^{ -x }).size() == 2));
}

namespace test_call {
  int f(int);
  static_assert(is_function_call(^^{ f(1) }));
}

// declaration_of: extract the variable from a decl_ref
namespace test_declaration_of {
  int x = 0;
  int y = 0;
  static_assert(declaration_of(^^{ x }) == ^^x);
  static_assert(declaration_of(^^{ y }) == ^^y);
  static_assert(declaration_of(^^{ x }) != ^^y);
}

// operands_of: get children of binary_op.
//
// Two things to note:
//  1. operands_of returns a std::vector, which cannot be stored in a constexpr
//     variable (non-transient constexpr allocation is ill-formed). Call it
//     inline so the vector stays transient within each constant expression.
//  2. The captured AST includes implicit conversions: the operands of `a + b`
//     are lvalue-to-rvalue ImplicitCastExpr nodes wrapping the decl_refs, so
//     the operand is a conversion. Strip it (its single operand) to reach
//     the underlying id-expression, as real pattern-matching code must.
namespace test_operands {
  int a = 1, b = 2;
  static_assert(operands_of(^^{ a + b }).size() == 2);
  static_assert(is_conversion(operands_of(^^{ a + b })[0]));
  static_assert(
      is_id_expression(operands_of(operands_of(^^{ a + b })[0])[0]));
  static_assert(
      is_id_expression(operands_of(operands_of(^^{ a + b })[1])[0]));
  static_assert(declaration_of(operands_of(operands_of(^^{ a + b })[0])[0]) ==
                ^^a);
  static_assert(declaration_of(operands_of(operands_of(^^{ a + b })[1])[0]) ==
                ^^b);
}

// Class member access ([expr.ref])
namespace test_member_access {
  struct Base { int bx = 0; };
  struct S : Base {
    int x = 0;
    int arr[3] = {};
    static inline int sx = 0;
    enum E { e0 } ee = e0;
    int f(int) { return 0; }
    static int sf(int) { return 0; }

    // An unqualified member name is `(*this).x` ([expr.prim.id.general]p2);
    // the front end models it as an arrow access over an implicit `this`.
    int implicit_access() {
      static_assert(is_class_member_access(^^{ x }));
      static_assert(is_arrow_access(^^{ x }));
      static_assert(is_this_expression(operands_of(^^{ x })[0]));
      static_assert(declaration_of(^^{ x }) == ^^S::x);
      static_assert(is_class_member_access(^^{ this->x }));
      static_assert(is_arrow_access(^^{ this->x }));
      static_assert(is_this_expression(operands_of(^^{ this->x })[0]));
      static_assert(is_class_member_access(^^{ (*this).x }));
      static_assert(!is_arrow_access(^^{ (*this).x }));
      // The object of an unqualified member call is reached through the callee.
      static_assert(is_function_call(^^{ f(1) }));
      static_assert(operands_of(^^{ f(1) }).size() == 1);
      static_assert(is_this_expression(operands_of(callee_of(^^{ f(1) }))[0]));
      return 0;
    }
  };
  struct Ptr { S* p; S* operator->() const { return p; } };

  S o;
  S* p = &o;
  Ptr sp{&o};
  int S::*pm = &S::x;

  // Kind, object operand, and the member named by declaration_of.
  static_assert(is_class_member_access(^^{ o.x }));
  static_assert(!is_operator_expression(^^{ o.x }));
  static_assert(!is_function_call(^^{ o.x }));
  static_assert(!is_id_expression(^^{ o.x }));
  static_assert(operands_of(^^{ o.x }).size() == 1);
  static_assert(is_id_expression(operands_of(^^{ o.x })[0]));
  static_assert(declaration_of(operands_of(^^{ o.x })[0]) == ^^o);
  static_assert(declaration_of(^^{ o.x }) == ^^S::x);
  static_assert(declaration_of(^^{ o.sx }) == ^^S::sx);
  static_assert(declaration_of(^^{ o.e0 }) == ^^S::e0);
  static_assert(declaration_of(^^{ o.bx }) == ^^Base::bx);
  static_assert(declaration_of(callee_of(^^{ o.f(1) })) == ^^S::f);
  static_assert(declaration_of(callee_of(^^{ p->f(1) })) == ^^S::f);
  static_assert(declaration_of(callee_of(^^{ o.sf(1) })) == ^^S::sf);

  // A static member named through the class is an id-expression, not a member
  // access; through an object it is a member access.
  static_assert(is_id_expression(^^{ S::sx }));
  static_assert(!is_class_member_access(^^{ S::sx }));
  static_assert(is_class_member_access(^^{ o.sx }));

  // Dot versus arrow. For `E1->E2` operands_of still gives E1 as written; the
  // object expression is `*E1` ([expr.ref]p2).
  static_assert(!is_arrow_access(^^{ o.x }));
  static_assert(is_arrow_access(^^{ p->x }));
  static_assert(!is_arrow_access(^^{ (*p).x }));
  static_assert(is_arrow_access(^^{ sp->x }));
  static_assert(!is_arrow_access(^^{ o.arr[1] }));

  // Overloaded `->` ([over.ref]): the object of the built-in arrow access is
  // the synthesized operator-> call.
  static_assert(is_class_member_access(^^{ sp->x }));
  static_assert(is_function_call(operands_of(^^{ sp->x })[0]));
  static_assert(expression_operator_of(operands_of(^^{ sp->x })[0]) ==
                operators::op_arrow);

  // A member call's operands are the written arguments only; the object is
  // the operand of the callee, a class member access.
  static_assert(is_function_call(^^{ o.f(1) }));
  static_assert(operands_of(^^{ o.f(1) }).size() == 1);
  static_assert(is_class_member_access(callee_of(^^{ o.f(1) })));
  static_assert(operands_of(callee_of(^^{ o.f(1) })).size() == 1);
  static_assert(declaration_of(operands_of(callee_of(^^{ o.f(1) }))[0]) ==
                ^^o);
  static_assert(is_arrow_access(callee_of(^^{ p->f(1) })));

  // Nested access, and member access as an operand.
  // (The array-to-pointer / lvalue-to-rvalue conversion wraps the access.)
  static_assert(is_subscript_expression(^^{ o.arr[1] }));
  static_assert(is_conversion(operands_of(^^{ o.arr[1] })[0]));
  static_assert(is_class_member_access(
      operands_of(operands_of(^^{ o.arr[1] })[0])[0]));
  static_assert(is_conversion(operands_of(^^{ o.x + 1 })[0]));
  static_assert(is_class_member_access(
      operands_of(operands_of(^^{ o.x + 1 })[0])[0]));

  // Pointer-to-member operators are binary operators, not class member access.
  // `->*` has an operator function name; `.*` cannot be overloaded and has
  // none.
  static_assert(is_operator_expression(^^{ o.*pm }));
  static_assert(!is_class_member_access(^^{ o.*pm }));
  static_assert(expression_operator_of(^^{ o.*pm }) == operators{});
  static_assert(expression_operator_of(^^{ p->*pm }) ==
                operators::op_arrow_star);

  // Negative cases.
  static_assert(!is_class_member_access(^^int));
  static_assert(!is_arrow_access(^^int));
  static_assert(!is_this_expression(^^int));
  static_assert(!is_arrow_access(^^{ 1 + 2 }));
  static_assert(!is_class_member_access(^^{ 1 + 2 }));
  static_assert(!is_this_expression(^^{ 1 + 2 }));
}

// Subscript expressions ([expr.sub]): built-in subscripting is a subscript
// expression but, unlike overloaded `a[i]`, not an operator expression.
namespace test_subscript {
  int arr[3] = {};
  struct V { int operator[](int) const { return 0; } } v;
  static_assert(is_subscript_expression(^^{ arr[1] }));
  static_assert(!is_operator_expression(^^{ arr[1] }));
  static_assert(operands_of(^^{ arr[1] }).size() == 2);
  static_assert(is_subscript_expression(^^{ v[1] }));
  static_assert(is_operator_expression(^^{ v[1] }));
  static_assert(is_function_call(^^{ v[1] }));
  static_assert(!is_subscript_expression(^^{ 1 + 2 }));
  static_assert(!is_subscript_expression(^^int));
}

// Splice: [:^^{ expr }:] evaluates the expression
namespace test_splice {
  constexpr int val = [:^^{ 1 + 2 }:];
  static_assert(val == 3);

  constexpr int x = 10;
  constexpr int val2 = [:^^{ x * 2 }:];
  static_assert(val2 == 20);
}

int main() {}

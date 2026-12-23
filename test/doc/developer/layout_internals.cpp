//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <concepts>
#include <cstdint>
#include <iostream>
#include <type_traits>

using namespace kwk::literals;

void stored_form_of_an_extent()
{
  //! [normalize_dimension]
  using kwk::__::normalize_dimension;
  using inner_t  = decltype(kwk::shape {3_c, 4_c});
  using shape_t  = kwk::shape<2, kwk::_, inner_t {}>;
  using stored_t = kwk::__::compressed_tuple<kwk::constant<2>, kwk::config::size_type, inner_t>;

  static_assert(std::same_as<decltype(normalize_dimension<2>), kwk::constant<2>>);
  static_assert(std::same_as<decltype(normalize_dimension<kwk::_>), kwk::config::size_type>);
  static_assert(std::same_as<decltype(normalize_dimension<inner_t {}>), inner_t>);
  static_assert(std::same_as<shape_t::storage_type, stored_t>);
  //! [normalize_dimension]
}

void base_class_of_a_shape()
{
  //! [as_sequence_t]
  using sequence_t = kwk::__::as_sequence_t<2, kwk::_>;
  using stored_t   = kwk::__::compressed_tuple<kwk::constant<2>, kwk::config::size_type>;

  static_assert(std::same_as<sequence_t, stored_t>);
  static_assert(std::same_as<kwk::shape<2, kwk::_>::storage_type, sequence_t>);
  static_assert(std::is_base_of_v<sequence_t, kwk::shape<2, kwk::_>>);
  static_assert(std::is_base_of_v<sequence_t, kwk::stride<2, kwk::_>>);
  //! [as_sequence_t]
}

void storage_of_the_extents()
{
  //! [compressed_tuple]
  constexpr auto s = kwk::shape {4, 3_c, 5};
  using storage_t  = decltype(s)::storage_type;

  static_assert(storage_t::rank == 3 && storage_t::stored_rank == 2);
  static_assert(storage_t::mapping[ 0 ] == 0 && storage_t::mapping[ 1 ] == -1);
  static_assert(storage_t::mapping[ 2 ] == 1);
  static_assert(get<0>(s.self()) == 4 && get<1>(s.self()) == 3 && get<2>(s.self()) == 5);
  static_assert(sizeof(s) == 2 * sizeof(kwk::config::size_type));
  static_assert(storage_t::follow_mapping<kumi::tuple<int, kwk::constant<3>>>());
  static_assert(!storage_t::follow_mapping<kumi::tuple<int, kwk::constant<4>>>());
  static_assert(!storage_t::follow_mapping<kumi::tuple<int, kwk::constant<3>, int, int>>());
  //! [compressed_tuple]
}

void value_of_a_literal()
{
  //! [literal_value]
  static_assert(kwk::__::literal_value<'2', '\'', '0', '0', '0'>() == 2000);
  static_assert(kwk::__::literal_value<'0', 'x', '1', '0'>() == 16);
  static_assert(kwk::__::literal_value<'0', 'b', '1', '0', '1'>() == 5);
  static_assert(kwk::__::literal_value<'0', '1', '7'>() == 15);
  //! [literal_value]
}

void storage_of_static_extents()
{
  //! [empty_product]
  using fixed_t = kwk::shape<2, 3>::storage_type;
  using mixed_t = kwk::shape<2, kwk::_>::storage_type;
  using empty_t = kwk::__::empty_product<kwk::constant<2>, kwk::constant<3>>;

  static_assert(std::same_as<fixed_t::parent, empty_t>);
  static_assert(std::same_as<mixed_t::parent, kumi::tuple<kwk::config::size_type>>);
  static_assert(sizeof(kwk::layout<kwk::shape<2, 3>, kwk::stride<3, 1>>) == 1);
  //! [empty_product]
}

void nesting_of_a_stride()
{
  //! [layout_cast]
  auto shp = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  auto strd = kwk::__::layout_cast<decltype(shp)>(kwk::stride {12_c, 4_c, 1_c});

  static_assert(std::same_as<decltype(strd),
                             decltype(kwk::stride {
                                 12_c, kwk::stride {4_c, 1_c}
  })>);
  static_assert(std::same_as<decltype(strd), decltype(kwk::to_stride(shp, kwk::order::row_major))>);
  //! [layout_cast]
}

void class_of_a_layout()
{
  //! [layout_t]
  auto t         = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  using shape_t  = decltype(kwk::shape {2_c, 3_c});
  using stride_t = decltype(kwk::stride {3_c, 1_c});
  using class_t  = kwk::__::layout_t<shape_t, stride_t>;

  static_assert(std::same_as<kwk::layout_of_t<decltype(t)>, class_t>);
  static_assert(class_t::ndim == 2 && std::is_empty_v<class_t>);
  static_assert(class_t {shape_t {}, stride_t {}}.size() == 6);
  static_assert(class_t {shape_t {}, stride_t {}}.cosize() == 6);
  //! [layout_t]
}

void slice_of_a_layout()
{
  //! [layout_slice]
  constexpr auto table = kwk::make_layout(kwk::shape {4_c, 6_c}, kwk::order::row_major);
  constexpr auto slice = table[ kwk::_, kwk::every(-2) ];
  constexpr auto first = get<0>(slice);
  constexpr auto cols  = get<1>(slice);

  static_assert(get<0>(first) == 0 && get<1>(first) == 5);
  static_assert(cols.shape() == kwk::shape {4, 3} && cols.stride() == kwk::stride {6, -2});
  static_assert(cols.size() == 12 && cols.cosize() == 15);
  //! [layout_slice]
}

void split_of_a_layout()
{
  //! [layout_split]
  constexpr auto l      = kwk::make_layout(kwk::shape {3_c, 4_c}, kwk::order::row_major);
  constexpr auto split  = l[ 1 ];
  constexpr auto nested = kwk::make_layout(
      kwk::shape {
          2_c, kwk::shape {3_c, 4_c}
  },
      kwk::order::row_major);

  static_assert(get<0>(split).shape() == kwk::shape {3_c});
  static_assert(get<0>(split).stride() == kwk::stride {4_c});
  static_assert(get<1>(split).shape() == kwk::shape {4_c});
  static_assert(get<1>(split).stride() == kwk::stride {1_c});
  static_assert(std::same_as<decltype(l[ 1, 2 ]), std::remove_cvref_t<decltype(l)>>);
  static_assert(nested.ndim == 3 && get<0>(nested[ 0, 0 ]).shape() == nested.shape());
  //! [layout_split]
}

void identifier_of_a_layout()
{
  //! [layout_id]
  using layout_t = decltype(kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::row_major));
  using option_t = kwk::__::self_property<layout_t, kwk::__::layout_id>;

  static_assert(std::is_base_of_v<option_t, layout_t>);
  static_assert(std::same_as<layout_t::identifier_type, kwk::__::layout_id>);
  static_assert(to_str(kwk::__::layout_id {}) == kwk::str {"Layout"});
  //! [layout_id]
}

void identifier_of_an_accessor()
{
  //! [accessor_id]
  static_assert(std::same_as<decltype(kwk::__::accessor), kwk::__::accessor_id const>);
  static_assert(to_str(kwk::__::accessor_id {}) == kwk::str {"Accessor"});
  //! [accessor_id]
}

void flat_axis_of_an_extent()
{
  //! [leading_rank_v]
  auto t = kwk::table(
      kwk::shape {
          kwk::shape {2_c, 3_c},
           4_c, 5_c
  },
      kwk::as<float>());
  using shape_t = kwk::shape_of_t<decltype(t)>;

  static_assert(kwk::__::leading_rank_v<shape_t, 0> == 0);
  static_assert(kwk::__::leading_rank_v<shape_t, 1> == 2);
  static_assert(kwk::__::leading_rank_v<shape_t, 2> == 3);
  //! [leading_rank_v]
}

void shape_of_a_partial_index()
{
  //! [inner_shape]
  auto t                = kwk::table(kwk::shape {2_c, 3_c, 4_c}, kwk::as<float>());
  using rows_t          = decltype(kwk::__::inner_shape<1>(t->shape()));
  constexpr auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  using group_t = decltype(kwk::__::inner_shape<1>(nested));

  static_assert(std::same_as<rows_t, decltype(kwk::shape {3_c, 4_c})>);
  static_assert(std::same_as<rows_t, kwk::shape_of_t<decltype(t[ 1 ])>>);
  static_assert(std::same_as<group_t, kwk::shape<kwk::shape {3_c, 4_c}>>);
  static_assert(kwk::__::inner_shape<2>(nested) == kwk::shape {4_c});
  static_assert(kwk::__::inner_shape<1>(kwk::shape {
                    2_c, 3_c, kwk::shape {4_c, 5_c}
  }) == kwk::shape {3_c, kwk::shape {4_c, 5_c}});
  //! [inner_shape]
}

void stride_of_a_partial_index()
{
  //! [inner_stride]
  auto t                = kwk::table(kwk::shape {2_c, 3_c, 4_c}, kwk::as<float>());
  using rows_t          = decltype(kwk::__::inner_stride<1>(t->stride()));
  constexpr auto nested = kwk::stride {
      12_c, kwk::stride {4_c, 1_c}
  };
  using group_t = decltype(kwk::__::inner_stride<1>(nested));

  static_assert(std::same_as<rows_t, decltype(kwk::stride {4_c, 1_c})>);
  static_assert(std::same_as<rows_t, kwk::stride_of_t<decltype(t[ 1 ])>>);
  static_assert(std::same_as<group_t, kwk::stride<kwk::stride {4_c, 1_c}>>);
  static_assert(kwk::__::inner_stride<2>(nested) == kwk::stride {1_c});
  constexpr auto kept = kwk::__::inner_stride<1>(kwk::stride {
      60_c, 20_c, kwk::stride {5_c, 1_c}
  });
  static_assert(kept ==
                    kwk::stride {
                        20_c, kwk::stride {5_c, 1_c}
  } &&
                kept.ndim == 2);
  //! [inner_stride]
}

void steps_of_a_tensor_product()
{
  //! [scale_stride]
  constexpr auto a = kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::row_major);
  constexpr auto b = kwk::make_layout(kwk::shape {4_c, 5_c}, kwk::order::row_major);

  static_assert(a.stride() == kwk::stride {3_c, 1_c} && b.size() == 20);
  static_assert(kwk::__::scale_stride(a.stride(), 20_c) == kwk::stride {60_c, 20_c});
  static_assert((a * b).stride() == kwk::stride {60_c, 20_c, 5_c, 1_c});
  //! [scale_stride]
}

void steps_of_a_division()
{
  //! [unscale_stride]
  constexpr auto a = kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::row_major);
  constexpr auto b = kwk::make_layout(kwk::shape {4_c, 5_c}, kwk::order::row_major);

  static_assert((a * b).stride() == kwk::stride {60_c, 20_c, 5_c, 1_c} && b.size() == 20);
  static_assert(kwk::__::unscale_stride(kwk::stride {60_c, 20_c}, 20_c) == a.stride());
  static_assert(((a * b) / b).stride() == a.stride());
  //! [unscale_stride]
}

void compactness_of_a_layout()
{
  //! [compact_mapping]
  constexpr auto shp = kwk::shape {2_c, 3_c};

  static_assert(kwk::__::compact_mapping(shp, kwk::stride {3_c, 1_c}));
  static_assert(kwk::__::compact_mapping(shp, kwk::stride {1_c, 2_c}));
  static_assert(!kwk::__::compact_mapping(shp, kwk::stride {1_c, 1_c}));
  static_assert(!kwk::__::compact_mapping(shp, kwk::stride {6_c, 2_c}));
  static_assert(kwk::is_compact(kwk::make_layout(shp, kwk::order::row_major)));
  //! [compact_mapping]
}

void mapping_of_the_row_major_order()
{
  //! [row_major_mapping]
  constexpr auto shp = kwk::shape {2_c, 3_c, 5_c};
  using mapping_t    = std::remove_cv_t<decltype(kwk::order::row_major.desc)>;

  static_assert(std::same_as<mapping_t, kwk::__::row_major_mapping>);
  static_assert(mapping_t {}(0, 3) == 0 && mapping_t {}(1, 3) == 1 && mapping_t {}(2, 3) == 2);
  static_assert(kwk::to_stride(shp, kwk::order::row_major) == kwk::stride {15_c, 5_c, 1_c});
  //! [row_major_mapping]
}

void mapping_of_the_column_major_order()
{
  //! [column_major_mapping]
  constexpr auto shp = kwk::shape {2_c, 3_c, 5_c};
  using mapping_t    = std::remove_cv_t<decltype(kwk::order::column_major.desc)>;

  static_assert(std::same_as<mapping_t, kwk::__::column_major_mapping>);
  static_assert(mapping_t {}(0, 3) == 2 && mapping_t {}(1, 3) == 1 && mapping_t {}(2, 3) == 0);
  static_assert(kwk::to_stride(shp, kwk::order::column_major) == kwk::stride {1_c, 2_c, 6_c});
  //! [column_major_mapping]
}

void rank_of_an_axis()
{
  //! [slot_of]
  constexpr auto shp      = kwk::shape {2_c, 3_c, 5_c};
  constexpr auto rotation = [](int p, int n) { return (p + 1) % n; };
  using rotation_t        = std::remove_cv_t<decltype(rotation)>;

  static_assert(kwk::__::slot_of<0, 3, rotation_t>() == 2);
  static_assert(kwk::__::slot_of<1, 3, rotation_t>() == 0);
  static_assert(kwk::__::slot_of<2, 3, rotation_t>() == 1);
  static_assert(kwk::to_stride(shp, kwk::storage_order = rotation) == kwk::stride {1_c, 10_c, 2_c});
  //! [slot_of]
}

void identifier_of_an_axis()
{
  //! [axis_]
  using columns_t = kwk::__::axis_<std::int32_t {1}>;

  static_assert(std::same_as<decltype(kwk::along<1>), columns_t const>);
  static_assert(columns_t::is_indexed && !columns_t::is_named);
  static_assert(decltype(kwk::height)::is_named);
  static_assert(kwk::along<1> == columns_t {});
  static_assert(!(kwk::along<1> == kwk::along<2>) && !(kwk::along<1> == kwk::height));
  //! [axis_]
}

void axes_of_a_collection()
{
  //! [axes_t]
  auto t             = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  using table_axes_t = kwk::axes_of_t<decltype(t)>;
  using rows_t       = kwk::__::axis_<std::int32_t {0}>;
  using columns_t    = kwk::__::axis_<std::int32_t {1}>;

  static_assert(std::same_as<table_axes_t, kwk::__::axes_t<rows_t, columns_t>>);
  static_assert(table_axes_t::naxes == 2 && std::is_empty_v<table_axes_t>);
  static_assert(get<1>(table_axes_t {}) == kwk::along<1>);
  //! [axes_t]
}

void axes_of_a_shape()
{
  //! [as_axes_t]
  auto t         = kwk::table(kwk::shape {2_c, 3}, kwk::as<float>());
  using flat_t   = kwk::__::as_axes_t<kwk::shape_of_t<decltype(t)>>;
  using nested_t = kwk::__::as_axes_t<decltype(kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  })>;

  static_assert(std::same_as<flat_t, kwk::axes_of_t<decltype(t)>>);
  static_assert(flat_t::naxes == 2 && nested_t::naxes == 4);
  static_assert(get<3>(nested_t {}) == kwk::along<3>);
  //! [as_axes_t]
}

void name_of_a_field()
{
  //! [field_label]
  using labeled_t =
      kumi::record<kumi::field<kumi::name<"f">, float>, kumi::field<kumi::name<"d">, double>>;
  auto t = kwk::table(kwk::shape {4_c}, kwk::as<labeled_t>());

  static_assert(kwk::__::field_label<labeled_t, 1>() == kwk::str {"d"});
  static_assert(kwk::__::field_label<kumi::tuple<float, double>, 1>() == kwk::str {"1"});
  static_assert(std::same_as<decltype(kumi::get<kumi::name<"d"> {}>(t[ 0 ])), double&>);
  //! [field_label]
}

void type_of_a_field()
{
  //! [element_value_t]
  using labeled_t =
      kumi::record<kumi::field<kumi::name<"f">, float>, kumi::field<kumi::name<"d">, double>>;
  using nested_t = kumi::tuple<int, kumi::tuple<char, float>>;

  static_assert(std::same_as<kumi::element_t<1, labeled_t>, kumi::field<kumi::name<"d">, double>>);
  static_assert(std::same_as<kwk::__::element_value_t<labeled_t, 1>, double>);
  static_assert(std::same_as<kwk::__::element_value_t<nested_t, 1>, kumi::tuple<char, float>>);
  //! [element_value_t]
}

void nesting_of_a_record()
{
  //! [has_nested_element_v]
  using flat_t   = kumi::tuple<int, char, float>;
  using nested_t = kumi::tuple<int, kumi::tuple<char, float>>;

  static_assert(kwk::__::has_nested_element_v<nested_t>);
  static_assert(!kwk::__::has_nested_element_v<flat_t>);
  static_assert(!kwk::__::has_nested_element_v<float>);
  //! [has_nested_element_v]
}

void count_of_the_leaves()
{
  //! [leaf_count_v]
  using record_t = kumi::tuple<char, kumi::tuple<double, char>, short>;
  auto t         = kwk::table(kwk::shape {4_c}, kwk::as<record_t>());

  static_assert(kwk::__::leaf_count_v<record_t> == 4);
  static_assert(kumi::size_v<kwk::topology_of_t<decltype(t)>> == 4);
  static_assert(kwk::__::leaf_count_v<float> == 1);
  //! [leaf_count_v]
}

void field_of_a_leaf()
{
  //! [top_element]
  using record_t = kumi::tuple<char, kumi::tuple<double, char>, short>;

  static_assert(std::same_as<kwk::leaves_t<record_t>, kumi::tuple<char, double, char, short>>);
  static_assert(kwk::__::top_element<record_t, 0>() == 0);
  static_assert(kwk::__::top_element<record_t, 1>() == 1);
  static_assert(kwk::__::top_element<record_t, 2>() == 1);
  static_assert(kwk::__::top_element<record_t, 3>() == 2);
  //! [top_element]
}

void leaf_inside_its_field()
{
  //! [local_leaf]
  using record_t = kumi::tuple<char, kumi::tuple<double, char>, short>;

  static_assert(std::same_as<kwk::leaves_t<record_t>, kumi::tuple<char, double, char, short>>);
  static_assert(kwk::__::local_leaf<record_t, 0>() == 0);
  static_assert(kwk::__::local_leaf<record_t, 1>() == 0);
  static_assert(kwk::__::local_leaf<record_t, 2>() == 1);
  static_assert(kwk::__::local_leaf<record_t, 3>() == 0);
  //! [local_leaf]
}

void values_of_the_leaves()
{
  //! [leafs_of]
  using record_t = kumi::tuple<int, kumi::tuple<char, float>>;
  constexpr record_t v {
      1, kumi::tuple {'a', 2.f}
  };

  static_assert(kwk::__::leafs_of<record_t>(v) == kumi::tuple {1, 'a', 2.f});
  static_assert(
      std::same_as<decltype(kwk::__::leafs_of<record_t>(v)), kumi::tuple<int, char, float>>);
  //! [leafs_of]
}

void leaves_of_a_field()
{
  //! [element_leafs_of]
  using record_t = kumi::tuple<int, kumi::tuple<char, float>>;
  constexpr record_t v {
      1, kumi::tuple {'a', 2.f}
  };

  static_assert(kwk::__::element_leafs_of<false, record_t, 0>(v) == kumi::tuple {1});
  static_assert(kwk::__::element_leafs_of<false, record_t, 1>(v) == kumi::tuple {'a', 2.f});
  static_assert(std::same_as<decltype(kwk::__::element_leafs_of<true, record_t, 1>(v)),
                             kumi::tuple<char const&, float const&>>);
  //! [element_leafs_of]
}

void references_to_the_leaves()
{
  //! [leaf_refs_of]
  using record_t = kumi::tuple<int, kumi::tuple<char, float>>;
  auto t         = kwk::table(kwk::shape {4_c}, kwk::as<record_t>());
  auto refs      = kwk::__::leaf_refs_of<record_t>(t[ 2 ]);

  static_assert(std::same_as<decltype(t[ 2 ]), kumi::tuple<int&, kumi::tuple<char&, float&>>>);
  static_assert(std::same_as<decltype(refs), kumi::tuple<int&, char&, float&>>);
  //! [leaf_refs_of]
}

void element_of_a_record()
{
  //! [build_nested]
  using record_t = kumi::tuple<int, kumi::tuple<char, float>>;
  auto  t        = kwk::table(kwk::shape {4_c}, kwk::as<record_t>());
  int   i        = 1;
  char  c        = 'a';
  float f        = 2.f;
  auto  e        = kwk::__::build_nested<record_t, 0>(kumi::tuple<int&, char&, float&> {i, c, f});

  static_assert(std::same_as<decltype(e), kumi::tuple<int&, kumi::tuple<char&, float&>>>);
  static_assert(std::same_as<decltype(e), decltype(t[ 2 ])>);
  //! [build_nested]
}

int main()
{
  stored_form_of_an_extent();
  base_class_of_a_shape();
  storage_of_the_extents();
  value_of_a_literal();
  storage_of_static_extents();
  nesting_of_a_stride();
  class_of_a_layout();
  slice_of_a_layout();
  split_of_a_layout();
  identifier_of_a_layout();
  identifier_of_an_accessor();
  flat_axis_of_an_extent();
  shape_of_a_partial_index();
  stride_of_a_partial_index();
  steps_of_a_tensor_product();
  steps_of_a_division();
  compactness_of_a_layout();
  mapping_of_the_row_major_order();
  mapping_of_the_column_major_order();
  rank_of_an_axis();
  identifier_of_an_axis();
  axes_of_a_collection();
  axes_of_a_shape();
  name_of_a_field();
  type_of_a_field();
  nesting_of_a_record();
  count_of_the_leaves();
  field_of_a_leaf();
  leaf_inside_its_field();
  values_of_the_leaves();
  leaves_of_a_field();
  references_to_the_leaves();
  element_of_a_record();
  std::cout << "layout internals checked\n";
}

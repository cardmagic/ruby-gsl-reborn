require 'test_helper'

# Argument checks for sizes, indexes and operand types. Each bad call here
# used to read or write outside a buffer, divide by zero, or dereference a
# NULL pointer. They now raise a Ruby exception, and the valid forms still
# return the expected values.
class GSLArgumentChecksTest < GSL::TestCase
  def empty_vector
    GSL::Vector[1.0, 2.0].subvector(0, 0)
  end

  def test_negative_matrix_sizes_raise
    assert_raises(RangeError) { GSL::Matrix.hilbert(-3) }
    assert_raises(RangeError) { GSL::Matrix.invhilbert(-3) }
    assert_raises(RangeError) { GSL::Matrix.pascal(-2) }
    assert_raises(RangeError) { GSL::Matrix.indgen(-2, 3) }
    assert_raises(RangeError) { GSL::Matrix::Complex.eye(-2) }
    assert_raises(RangeError) { GSL::Matrix::Complex.identity(-3) }
    assert_equal [2, 2], GSL::Matrix.hilbert(2).size
    assert_equal [3, 3], GSL::Matrix::Complex.eye(3).size
  end

  def test_combination_index_and_value_are_checked
    c = GSL::Combination.calloc(4, 2)
    assert_raises(IndexError) { c.set(3, 1) }
    assert_raises(IndexError) { c.set(-1, 1) }
    assert_raises(IndexError) { c.get(2) }
    assert_raises(ArgumentError) { c.set(1, 9) }
    c.set(1, 3)
    assert_equal [0, 3], c.data.to_a
  end

  def test_rotate_needs_three_elements
    assert_raises(ArgumentError) { GSL::Vector[1.0].rotateY(0.5) }
    assert_raises(ArgumentError) { GSL::Vector[1.0, 2.0, 3.0, 4.0].rotateX(0.5) }
    r = GSL::Vector[1.0, 0.0, 0.0].rotateZ(Math::PI / 2)
    assert_in_delta 0.0, r[0], 1e-12
    assert_in_delta 1.0, r[1], 1e-12
  end

  def test_rotate_reads_strided_views
    m = GSL::Matrix[[1.0, 9.0], [0.0, 9.0], [0.0, 9.0]]
    r = m.col(0).rotateZ(Math::PI / 2)
    assert_in_delta 0.0, r[0], 1e-12
    assert_in_delta 1.0, r[1], 1e-12
    assert_in_delta 0.0, r[2], 1e-12
  end

  def test_fft_convolution_needs_equal_lengths
    assert_raises(ArgumentError) { GSL::Vector[1.0, 2, 3, 4, 5, 6].convolve(GSL::Vector[1.0, 2]) }
    assert_raises(ArgumentError) { GSL::Vector[1.0, 2, 3, 4].correlate(GSL::Vector[1.0, 2]) }
    out = GSL::Vector[1.0, 2, 3, 4].convolve(GSL::Vector[1.0, 0, 0, 0])
    [1.0, 2.0, 3.0, 4.0].each_with_index { |x, i| assert_in_delta x, out[i], 1e-9 }
  end

  def test_histogram_percentile_stays_in_range
    assert_in_delta 4.0, GSL::Histogram.alloc(4, [0.0, 4.0]).median, 1e-12
    h = GSL::Histogram.alloc(4, [0.0, 4.0])
    h.increment(1.0)
    assert_in_delta 4.0, h.percentile(1.0), 1e-12
    assert_in_delta 1.0, h.percentile_inv(10.0), 1e-12
  end

  def test_bsearch_indexes_are_checked
    v = GSL::Vector[1.0, 2, 3, 4]
    assert_equal 1, v.bsearch(2.5)
    assert_equal 1, v.bsearch(2.5, 0, 3)
    assert_raises(RangeError) { v.bsearch(2.5, 0, 100_000) }
    assert_raises(RangeError) { v.bsearch(2.5, -1, 3) }
    assert_raises(ArgumentError) { v.bsearch(2.5, 3, 0) }
  end

  def test_ary_to_gv_needs_an_array
    assert_raises(TypeError) { GSL::Vector.ary_to_gv(5) }
  end

  def test_complex_scalar_with_complex_vector_and_matrix
    z = GSL::Complex.alloc(1.0, 2.0)
    prod = z * GSL::Vector::Complex[[1.0, 0.0], [0.0, 1.0]]
    assert_equal [1.0, 2.0, -2.0, 1.0], prod.to_a
    quot = GSL::Complex.alloc(2.0, 0.0) / GSL::Vector::Complex[[1.0, 0.0], [2.0, 0.0]]
    assert_equal [2.0, 0.0, 1.0, 0.0], quot.to_a
    m = GSL::Complex.alloc(2.0, 0.0) * GSL::Matrix::Complex.eye(2)
    assert_in_delta 2.0, m[0, 0].re, 1e-12
    assert_in_delta 0.0, m[0, 1].re, 1e-12
  end

  def test_lu_det_keeps_the_permutation_and_checks_shape
    m = GSL::Matrix[[4.0, 3.0], [6.0, 3.0]]
    assert_in_delta(-6.0, GSL::Linalg::LU.det(m), 1e-12)
    assert_in_delta(-6.0, GSL::Linalg::LU.det(m, GSL::Permutation.alloc(2), 1), 1e-12)
    assert_raises(ArgumentError) { GSL::Linalg::LU.det(m, GSL::Permutation.alloc(3), 1) }
    assert_raises(ArgumentError) { GSL::Linalg::LU.det(GSL::Matrix.alloc(2, 3)) }
  end

  def test_complex_lu_lndet_needs_a_square_matrix
    assert_raises(ArgumentError) { GSL::Matrix::Complex.alloc(2, 3).LU_lndet }
    assert_in_delta 0.0, GSL::Matrix::Complex.eye(2).LU_lndet, 1e-12
  end

  def test_weighted_stats_need_matching_sizes
    x = GSL::Vector[1.0, 2, 3]
    short = GSL::Vector[1.0]
    assert_raises(ArgumentError) { x.wmean(short) }
    assert_raises(ArgumentError) { x.wvariance(short, 2.0) }
    assert_raises(ArgumentError) { x.wabsdev(short, 2.0) }
    assert_raises(ArgumentError) { x.wskew_m_sd(short, 2.0, 1.0) }
    assert_raises(ArgumentError) { x.wkurtosis_m_sd(short, 2.0, 1.0) }
    assert_in_delta 2.0, x.wmean(GSL::Vector[1.0, 1, 1]), 1e-12
  end

  def test_stats_on_empty_data_raise
    v = empty_vector
    assert_raises(ArgumentError) { GSL::Stats.max(v) }
    assert_raises(ArgumentError) { GSL::Stats.min(v) }
    assert_raises(ArgumentError) { GSL::Stats.minmax(v) }
    assert_raises(ArgumentError) { GSL::Stats.max_index(v) }
    assert_raises(ArgumentError) { GSL::Stats.min_index(v) }
    assert_raises(ArgumentError) { GSL::Stats.minmax_index(v) }
    assert_raises(ArgumentError) { GSL::Stats.median_from_sorted_data(v) }
    assert_raises(ArgumentError) { GSL::Stats.median(v) }
    assert_raises(ArgumentError) { GSL::Stats.lag1_autocorrelation(v) }
    assert_raises(ArgumentError) { v.quantile_from_sorted_data(0.5) }
  end

  def test_vector_min_max_on_empty_raise
    v = empty_vector
    %i[max min minmax maxmin max_index min_index minmax_index maxmin_index].each do |name|
      assert_raises(ArgumentError, name.to_s) { v.send(name) }
    end
    assert_equal 3.0, GSL::Vector[1.0, 3, 2].max
    assert_equal [0, 1], GSL::Vector[1.0, 3, 2].minmax_index
  end

  def test_quantile_fraction_is_checked
    v = GSL::Vector[1.0, 2, 3]
    assert_raises(ArgumentError) { v.quantile_from_sorted_data(Float::NAN) }
    assert_raises(ArgumentError) { v.quantile_from_sorted_data(1.5) }
    assert_in_delta 2.0, v.quantile_from_sorted_data(0.5), 1e-12
  end

  def test_poly_eval_checks_coefficient_count
    assert_raises(ArgumentError) { GSL::Poly.eval(GSL::Vector[], 1.0) }
    assert_raises(ArgumentError) { GSL::Poly.eval(GSL::Vector[1.0, 2.0], 5, 3.0) }
    assert_raises(ArgumentError) { GSL::Poly.eval(GSL::Vector[1.0, 2.0], -1, 3.0) }
    assert_raises(ArgumentError) { GSL::Poly.complex_eval([], 1.0) }
    assert_raises(ArgumentError) { GSL::Poly[].eval(1.0) }
    assert_in_delta 7.0, GSL::Poly.eval(GSL::Vector[1.0, 2.0], 3.0), 1e-12
    assert_in_delta 1.0, GSL::Poly.eval(GSL::Vector[1.0, 2.0], 1, 3.0), 1e-12
    assert_in_delta 7.0, GSL::Poly.complex_eval([1.0, 2.0], 3.0), 1e-12
    assert_in_delta 7.0, GSL::Poly[1.0, 2.0].eval(3.0), 1e-12
  end

  def test_integer_division_by_zero_raises
    a = GSL::Vector::Int[4, 6]
    assert_raises(ZeroDivisionError) { a.div!(GSL::Vector::Int[2, 0]) }
    assert_equal [4, 6], a.to_a
    a.div!(GSL::Vector::Int[2, 3])
    assert_equal [2, 2], a.to_a
    assert_raises(ZeroDivisionError) { GSL::Matrix::Int[[4, 6]] / GSL::Matrix::Int[[2, 0]] }
    assert_equal [[2, 2]], (GSL::Matrix::Int[[4, 6]] / GSL::Matrix::Int[[2, 3]]).to_a
  end

  def test_integer_division_by_zero_scalar_raises
    a = GSL::Vector::Int[4, 6]
    assert_raises(ZeroDivisionError) { a.div!(0) }
    assert_equal [4, 6], a.to_a
    assert_raises(ZeroDivisionError) { GSL::Matrix::Int[[4, 6]] / 0 }
    assert_raises(ZeroDivisionError) { GSL::Matrix::Int[[4, 6]] / 0.5 }
  end

  def test_subvector_ranges_stay_inside_the_vector
    v = GSL::Vector[1.0, 2.0, 3.0, 4.0]
    assert_raises(GSL::ERROR::EINVAL) { v[4, -2] }
    assert_raises(GSL::ERROR::EINVAL) { GSL::Vector::Int[1, 2, 3, 4][4, -2] }
    assert_raises(GSL::ERROR::EINVAL) { v[0, 2, 3] }
    assert_raises(RangeError) { v[-5, 2] }
    assert_raises(GSL::ERROR::EINVAL) { v.subvector_with_stride(1, -1, 3) }
    assert_raises(GSL::ERROR::EINVAL) { GSL::Vector::Complex.alloc(4).subvector_with_stride(0, 2, 3) }
    assert_equal [4.0, 3.0], v[3, -2].to_a
    assert_equal [1.0, 3.0], v[0, 2, 2].to_a
    assert_equal [4.0, 3.0, 2.0, 1.0], v.subvector_with_stride(3, -1, 4).to_a
  end

  def test_complex_lu_det_needs_a_square_matrix
    assert_raises(ArgumentError) { GSL::Matrix::Complex.alloc(2, 1).LU_det }
    assert_raises(ArgumentError) { GSL::Linalg::Complex::LU.det(GSL::Matrix::Complex.alloc(2, 1)) }
    det = GSL::Matrix::Complex.eye(3).LU_det
    assert_in_delta 1.0, det.real, 1e-12
    assert_in_delta 0.0, det.imag, 1e-12
  end

  def test_divided_differences_check_sizes
    assert_raises(ArgumentError) { GSL::Poly.dd_init(GSL::Vector[1.0, 2.0, 3.0], GSL::Vector[1.0]) }
    xa = GSL::Vector[1.0, 2.0, 3.0]
    dd = GSL::Poly.dd_init(xa, GSL::Vector[1.0, 4.0, 9.0])
    assert_raises(ArgumentError) { dd.eval(GSL::Vector[1.0], 2.5) }
    assert_raises(ArgumentError) { dd.taylor(0.0, xa, 10) }
    assert_raises(ArgumentError) { dd.taylor(0.0, xa, -1) }
    assert_in_delta 6.25, dd.eval(xa, 2.5), 1e-12
    assert_equal [0.0, 0.0, 1.0], dd.taylor(0.0, xa).to_a
  end

  def test_eval_derivs_needs_a_positive_length
    assert_raises(RangeError) { GSL::Poly.eval_derivs([1.0, 2.0], 1.0, -1) }
    assert_raises(ArgumentError) { GSL::Poly.eval_derivs([1.0, 2.0], 1.0, 0) }
    assert_raises(ArgumentError) { GSL::Poly.eval_derivs([], 1.0) }
    assert_raises(RangeError) { GSL::Poly[1.0, 2.0].eval_derivs(1.0, -3) }
    assert_equal [17.0, 14.0, 6.0, 0.0], GSL::Poly.eval_derivs([1.0, 2.0, 3.0], 2.0)
  end

  def test_histogram_rebin_factor_must_be_positive
    h = GSL::Histogram.alloc(4, [0, 4])
    assert_raises(ArgumentError) { h.rebin(0) }
    assert_raises(ArgumentError) { h.rebin(-1) }
    assert_equal 2, h.rebin(2).bins
  end

  def test_poly_deconv_checks_the_divisor
    assert_raises(ZeroDivisionError) { GSL::Poly::Int.deconv(GSL::Poly::Int[4], GSL::Vector::Int.alloc(2)) }
    assert_raises(ArgumentError) { GSL::Poly::Int.deconv(GSL::Poly::Int[1, 2], GSL::Poly::Int[1, 2, 3]) }
    assert_equal [2.0, 1.0], GSL::Poly.deconv(GSL::Poly[2.0, 3.0, 1.0], GSL::Poly[1.0, 1.0]).to_a
  end

  def test_complex_matrix_dimensions_are_checked
    assert_raises(RangeError) { GSL::Matrix::Complex.alloc(-2**31, -2**31) }
    assert_raises(RangeError) { GSL::Matrix::Complex.calloc(-1, 2) }
    assert_raises(RangeError) { GSL::Matrix::Complex.calloc(2**30, 2**30) }
    assert_raises(RangeError) { GSL::Matrix::Complex.eye(2**30) }
    assert_raises(RangeError) { GSL::Matrix::Complex.identity(2**30) }
    assert_raises(RangeError) { GSL::Matrix::Complex.indgen(2**30, 2**30) }
    assert_equal [2, 3], GSL::Matrix::Complex[2, 3].size
  end

  def test_matrix_power_rejects_a_negative_exponent
    m = GSL::Matrix.alloc([1.0, 1.0, 0.0, 1.0], 2, 2)
    assert_raises(ArgumentError) { m.power(-1) }
    assert_raises(ArgumentError) { m ** -2 }
    assert_raises(ArgumentError) { GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2) ^ -3 }
    assert_equal [[1.0, 3.0], [0.0, 1.0]], (m ** 3).to_a
  end

  def test_circulant_of_an_empty_vector_is_empty
    assert_equal [0, 0], GSL::Matrix.circulant([]).size
    assert_equal [0, 0], GSL::Vector.alloc(0).to_m_circulant.size
    assert_equal [0, 0], GSL::Matrix::Int.circulant([]).size
    assert_equal [0, 0], GSL::Vector::Int.alloc(0).to_m_circulant.size
    assert_equal [[3.0, 1.0, 2.0], [2.0, 3.0, 1.0], [1.0, 2.0, 3.0]],
                 GSL::Matrix.circulant([1.0, 2.0, 3.0]).to_a
  end

  def test_random_direction_needs_a_positive_dimension
    r = GSL::Rng.alloc
    assert_raises(ArgumentError) { r.dir_nd(0) }
    assert_raises(RangeError) { r.dir_nd(-1) }
    assert_raises(ArgumentError) { GSL::Ran.dir_nd(r, 0) }
    assert_equal 3, r.dir_nd(3).size
  end

  def test_poisson_mean_must_be_finite_and_in_range
    r = GSL::Rng.alloc
    assert_raises(RangeError) { r.poisson(Float::INFINITY) }
    assert_raises(RangeError) { r.poisson(Float::NAN) }
    assert_raises(RangeError) { GSL::Ran.poisson(r, 1e300) }
    assert_raises(RangeError) { r.poisson(1e300, 2) }
    assert_kind_of Integer, r.poisson(3.0)
    assert_equal 2, r.poisson(1e9, 2).size
    calls = 0
    mean = Object.new
    mean.define_singleton_method(:to_f) { (calls += 1) == 1 ? 3.0 : Float::INFINITY }
    assert_kind_of Integer, r.poisson(mean)
    assert_equal 1, calls
  end

  def test_dirichlet_vectors_must_match_alpha
    r = GSL::Rng.alloc
    alpha = GSL::Vector[1.0, 2.0, 3.0]
    assert_raises(ArgumentError) { r.dirichlet(alpha, GSL::Vector.alloc(1)) }
    assert_raises(ArgumentError) { GSL::Ran.dirichlet_pdf(alpha, GSL::Vector[0.5]) }
    assert_raises(ArgumentError) { GSL::Ran.dirichlet_lnpdf(alpha, GSL::Vector[0.5]) }
    out = GSL::Vector.alloc(3)
    r.dirichlet(alpha, out)
    assert_in_delta 1.0, out.sum, 1e-12
    assert_in_delta 4.5, GSL::Ran.dirichlet_pdf(alpha, GSL::Vector[0.2, 0.3, 0.5]), 1e-9
  end

  def test_shuffle_count_must_fit_the_object
    r = GSL::Rng.alloc
    perm = GSL::Permutation.alloc(2)
    perm.init
    assert_raises(ArgumentError) { r.shuffle(perm, 8) }
    assert_raises(ArgumentError) { GSL::Ran.shuffle(r, GSL::Vector[1.0, 2.0], 9) }
    assert_raises(RangeError) { r.shuffle(GSL::Vector[1.0, 2.0], -1) }
    assert_raises(TypeError) { r.shuffle('x') }
    assert_nil r.shuffle(GSL::Vector.alloc(0))
    v = GSL::Vector[1.0, 2.0, 3.0, 4.0]
    assert_nil r.shuffle(v, 2)
    assert_equal [3.0, 4.0], v.to_a[2, 2]
    assert_equal [1.0, 2.0], v.to_a[0, 2].sort
    GSL::Ran.shuffle(r, perm, 2)
    assert_equal [0, 1], perm.to_a.sort
  end

  def test_vector_delete_returns_the_deleted_value
    v = GSL::Vector[1.0, 100.0, 3.0]
    assert_equal 100.0, v.delete(100.0)
    assert_equal [1.0, 3.0], v.to_a
    assert_nil v.delete(5.0)
    assert_nil GSL::Vector[1.0, 2.0].delete(-9.223372036854776e+18)
    vi = GSL::Vector::Int[1, 7, 3, 7]
    assert_equal 7, vi.delete(7)
    assert_equal [1, 3], vi.to_a
    assert_nil vi.delete(5)
    assert_raises(RangeError) { vi.delete(2**40) }
  end

  def test_blas_flags_are_checked
    a = GSL::Matrix[[2.0]]
    x = GSL::Vector[3.0]
    assert_raises(ArgumentError) { a.dsymv(2, -1.0, x) }
    assert_raises(ArgumentError) { GSL::Blas.dtrmv(9, 9, 9, a, x) }
    assert_raises(ArgumentError) { GSL::Blas.dgemm(1, GSL::Blas::NoTrans, 1.0, a, a) }
    assert_raises(ArgumentError) { GSL::Blas.dsyr(0, 1.0, x, a) }
    assert_equal [6.0], GSL::Blas.dtrmv(GSL::Blas::Upper, GSL::Blas::NoTrans,
                                        GSL::Blas::NonUnit, a, x).to_a
    assert_equal [[4.0]], GSL::Blas.dgemm(GSL::Blas::NoTrans, GSL::Blas::NoTrans, 1.0, a, a).to_a
  end

  def test_matrix_power_with_a_huge_exponent_returns
    assert_equal [[1.0]], GSL::Matrix[[1.0]].power(2**31).to_a
    assert_equal [[0.0, 0.0], [0.0, 1.0]], GSL::Matrix[[0.5, 0.0], [0.0, 1.0]].power(2**60).to_a
    assert_equal [[1]], GSL::Matrix::Int[[-1]].power(2**32).to_a
    assert_equal [[8.0, 5.0], [5.0, 3.0]], GSL::Matrix[[1.0, 1.0], [1.0, 0.0]].power(5).to_a
    assert_equal [[8, 5], [5, 3]], GSL::Matrix::Int[[1, 1], [1, 0]].power(5).to_a
    assert_equal [[2.0]], GSL::Matrix[[2.0]].power(0).to_a
  end

  def test_negative_binomial_probability_must_be_positive
    r = GSL::Rng.alloc
    assert_raises(ArgumentError) { r.pascal(0.0, 7) }
    assert_raises(ArgumentError) { r.negative_binomial(0.0, 7) }
    assert_raises(ArgumentError) { r.negative_binomial(Float::NAN, 7) }
    assert_raises(ArgumentError) { GSL::Ran.negative_binomial(r, 1.5, 3) }
    assert_raises(RangeError) { r.negative_binomial(1e-300, 7) }
    assert_equal 0, r.pascal(1.0, 3)
    assert_kind_of Integer, r.negative_binomial(0.5, 3)
  end

  def test_dht_sizes_and_indexes_are_checked
    assert_raises(RangeError) { GSL::Dht.alloc(-2) }
    assert_raises(RangeError) { GSL::Dht.alloc(-2, 0.0, 1.0) }
    d = GSL::Dht.alloc(4, 0.0, 1.0)
    assert_raises(RangeError) { d.x_sample(4) }
    assert_raises(RangeError) { d.x_sample(-1) }
    assert_raises(RangeError) { d.k_sample([0, 9]) }
    assert_raises(RangeError) { d.k_sample(GSL::Vector::Int[0, 100]) }
    assert_raises(RangeError) { d.coef(9, 0) }
    assert_raises(RangeError) { d.num(0, 9) }
    assert_raises(RangeError) { d.sample(0, 9) }
    assert_raises(ArgumentError) { d.apply(GSL::Vector[1.0, 2.0]) }
    assert_raises(ArgumentError) { d.apply(GSL::Vector[1.0, 2.0, 3.0, 4.0], GSL::Vector.alloc(1)) }
    assert_kind_of Float, d.x_sample(3)
    assert_equal 2, d.k_sample(GSL::Vector::Int[0, 1]).size
    assert_equal 4, d.apply(GSL::Vector[1.0, 2.0, 3.0, 4.0]).size
    out = GSL::Vector.alloc(4)
    d.apply(GSL::Vector[1.0, 2.0, 3.0, 4.0], out)
    assert_equal d.apply(GSL::Vector[1.0, 2.0, 3.0, 4.0]).to_a, out.to_a
  end

  def test_histogram_of_an_empty_vector_raises
    assert_raises(ArgumentError) { GSL::Vector.alloc(0).histogram(3) }
    assert_raises(ArgumentError) { GSL::Vector::Int.alloc(0).histogram(3) }
    assert_equal 3, GSL::Vector[1.0, 2.0, 3.0].histogram(3).bins
    assert_equal 3, GSL::Vector::Int[1, 2, 3].histogram(3).bins
  end

  def test_beta_shapes_must_be_positive
    r = GSL::Rng.alloc
    assert_raises(ArgumentError) { r.beta(-2, 1) }
    assert_raises(ArgumentError) { r.beta(1, -3) }
    assert_raises(ArgumentError) { r.beta(-3, 0.5, 5) }
    assert_raises(ArgumentError) { GSL::Ran.beta(r, 0, 1) }
    assert_raises(ArgumentError) { r.beta(Float::NAN, 1) }
    assert_in_delta 0.5, r.beta(2, 3), 0.5
    assert_equal 3, r.beta(0.5, 0.5, 3).size
    assert_equal 4, GSL::Ran.beta(r, 2, 3, 4).size
  end

  def test_gaussian_tail_cutoff_must_square_to_a_finite_number
    r = GSL::Rng.alloc
    assert_raises(RangeError) { r.gaussian_tail(1e300, 1) }
    assert_raises(RangeError) { r.gaussian_tail(1.0, 0.0) }
    assert_raises(RangeError) { r.gaussian_tail(1e300, 1, 3) }
    assert_raises(RangeError) { GSL::Ran.gaussian_tail(r, 1e300, 1) }
    assert_operator r.gaussian_tail(2.0, 1.0), :>=, 2.0
    assert_operator r.gaussian_tail(1e150), :>=, 1e150
    assert_kind_of Float, r.gaussian_tail(-1e300, 1)
  end

  def test_random_matrix_sizes_must_be_non_negative
    assert_raises(RangeError) { GSL::Matrix.randn(-2**31, 0) }
    assert_raises(RangeError) { GSL::Matrix.rand(2, -1) }
    assert_raises(RangeError) { GSL::Matrix.rand(2, -1, GSL::Rng.alloc) }
    assert_equal [2, 3], GSL::Matrix.randn(2, 3).size
    assert_equal [2, 3], GSL::Matrix.rand(2, 3, GSL::Rng.alloc).size
  end

  def test_binomial_probability_must_be_between_zero_and_one
    r = GSL::Rng.alloc
    assert_raises(ArgumentError) { r.binomial(Float::NAN, 7) }
    assert_raises(ArgumentError) { r.binomial(1.5, 7) }
    assert_raises(ArgumentError) { r.binomial_tpe(-0.1, 7) }
    assert_raises(ArgumentError) { GSL::Ran.binomial(r, Float::NAN, 7) }
    assert_operator r.binomial(0.3, 7), :<=, 7
    assert_equal 7, r.binomial_tpe(1.0, 7)
  end

  def test_polynomial_roots_need_finite_coefficients_and_a_sane_size
    assert_raises(ArgumentError) { GSL::Poly.complex_solve(-Float::INFINITY, 8, -4) }
    assert_raises(ArgumentError) { GSL::Poly[1, 2, Float::INFINITY].roots }
    assert_raises(ArgumentError) { GSL::Poly.complex_solve(GSL::Vector[1, 2, 3], 0) }
    assert_raises(ArgumentError) { GSL::Poly.complex_solve(GSL::Vector[1, 2, 3], 9) }
    assert_raises(ArgumentError) { GSL::Poly.complex_solve([1, 2, 3], 5) }
    assert_raises(ArgumentError) { GSL::Poly.complex_solve(5) }
    assert_equal 2, GSL::Poly.complex_solve(GSL::Vector[1, 2, 3, 4], 3).size
    assert_equal 2, GSL::Poly[1, 2, 3].roots.size
    assert_equal 2, GSL::Poly::Int[1, 2, 3].roots.size
    assert_raises(ArgumentError) { GSL::Poly::Int.complex_solve(GSL::Vector::Int[1, 2, 3], 0) }
  end

  # Dividing -2**31 by -1 used to trap. That call also overflows in the
  # remainder product (known, separate UB), so this covers the -1 divisor path.
  def test_integer_deconv_by_minus_one
    q, r = GSL::Poly::Int.deconv(GSL::Poly::Int[6, 5, 1], GSL::Poly::Int[-2, -1])
    assert_equal [], r.to_a
    assert_equal [-3, -1], q.to_a
    q, = GSL::Poly.deconv(GSL::Poly[6, 5, 1], GSL::Poly[2, 1])
    assert_equal [3.0, 1.0], q.to_a
  end

  # info and inspect used to print the class name into a fixed stack buffer,
  # so a subclass with a long name overflowed it.
  LONG_CLASS_NAME = "LongName" + "x" * 300

  def long_named(base, tag)
    name = LONG_CLASS_NAME + tag
    return Object.const_get(name) if Object.const_defined?(name)
    Object.const_set(name, Class.new(base))
  end

  def assert_names_class(obj, *methods)
    methods.each do |m|
      assert_includes obj.public_send(m).to_s, obj.class.name, "#{obj.class.superclass}##{m}"
    end
  end

  def test_info_and_inspect_with_a_long_class_name
    assert_names_class(long_named(GSL::Poly, "Poly")[1, 2], :info, :inspect)
    assert_names_class(long_named(GSL::Poly::Int, "PolyInt")[1, 2], :info, :inspect)
    assert_names_class(long_named(GSL::Vector, "Vector")[1, 2], :info, :inspect)
    assert_names_class(long_named(GSL::Vector::Int, "VectorInt")[1, 2], :info, :inspect)
    assert_names_class(long_named(GSL::Vector::Complex, "VectorComplex").alloc(2), :info, :inspect)
    assert_names_class(long_named(GSL::Matrix, "Matrix").zeros(2, 2), :info, :inspect)
    assert_names_class(long_named(GSL::Matrix::Int, "MatrixInt").zeros(2, 2), :info, :inspect)
    assert_names_class(long_named(GSL::Complex, "Complex").alloc(1, 2), :inspect)
    assert_names_class(long_named(GSL::Permutation, "Permutation").alloc(3), :info, :inspect)
    assert_names_class(long_named(GSL::Block, "Block").alloc(3), :info, :inspect)
    assert_names_class(long_named(GSL::Interp, "Interp").alloc("linear", 3), :info)
    assert_names_class(long_named(GSL::Spline, "Spline").alloc("linear", 3), :info)
    assert_names_class(long_named(GSL::Interp2d, "Interp2d").alloc(GSL::Interp2d::BILINEAR, 2, 2), :info)
    assert_names_class(long_named(GSL::Sf::Result, "SfResult").new, :inspect)
  end

  # Two values with three-digit exponents need more than the old 32 bytes.
  def test_sf_result_to_s_with_tiny_values
    r = GSL::Sf.exp_e(-300)
    assert_match(/\A\S+e-131 \S+e-1\d\d\z/, r.to_s)
  end

  # The plot command is built in a fixed buffer; an option that does not fit
  # now raises instead of writing past it, before gnuplot is started.
  def test_vector_plot_rejects_an_option_that_does_not_fit
    assert_raises(ArgumentError) { GSL::Vector.plot(GSL::Vector[1, 2], "x" * 2000) }
  end
end

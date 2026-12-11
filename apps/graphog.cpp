/// @file graphog.cpp
///
/// Pulls together a variety of different algorithms
/// for pathfinding on graphs.
///
/// @author dharabor & Ryan Hechenberger
/// @date 2025-11-28

#include <warthog/config.h>

#include <warthog/forward.h>

#include <warthog/domain/grid.h>
#include <warthog/domain/static_adj_graph.h>
#include <warthog/heuristic/euclidean_heuristic.h>
#include <warthog/heuristic/great_distance_heuristic.h>
#include <warthog/heuristic/zero_heuristic.h>
#include <warthog/io/dimacs_parser.h>
#include <warthog/search/graph_expansion_policy.h>
#include <warthog/search/unidirectional_search.h>
#include <warthog/util/pqueue.h>
#include <warthog/util/string.h>

#ifdef WARTHOG_POSTHOC
/// TODO: integrate posthoc into graphs
#undef WARTHOG_POSTHOC
#endif

#ifdef WARTHOG_POSTHOC
#include <warthog/io/grid_trace.h>
#endif

#include "cfg.h"

#include <format>
#include <iostream>
#include <ranges>
#include <string>
#include <variant>

#ifndef WARTHOG_GNU_DEBUG
#include <fenv.h>
#endif

namespace
{
// check computed solutions are optimal
int checkopt = 0;
// print debugging info during search
int verbose = 0;
// display program help on startup
int print_help = 0;
// run only this snapshot, or -1 for all
int snapshot_id = -1;
// run only this inst, or -1 for all
int filter_id = -1;

enum class distance_type
{
	none,
	euclidean,
	spherical,
	great_circle,
	vincenty,
	exact,
	haversine,
	fast,
	approx,
};
std::string h_function_name;
distance_type h_function = distance_type::none;
std::string g_function_name;
distance_type g_function = distance_type::none;

#ifdef WARTHOG_POSTHOC
// write trace to file, empty string to disable
std::string trace_file;
using listener_grid = ::warthog::io::grid_trace;
using listener_type = std::tuple<listener_grid>;
#else
using listener_type = std::tuple<>;
#endif

void
help(std::ostream& out)
{
	out << "warthog version " WARTHOG_VERSION "\n";
	out << "==> manual <==\n"
	    << "This program solves/generates grid-based pathfinding "
	       "problems using the\n"
	    << "map/scenario format from the 2014 Grid-based Path Planning "
	       "Competition\n\n";

	out << "The following are valid parameters for SOLVING instances:\n"
	    << "\t--alg [alg] (required)\n"
	    << "\t--scen [p2p file] (required)\n"
	    << "\t--graph [gr file] (required)\n"
	    << "\t--coord [co file] (optional)\n"
	    << "\t--h [dist-type] (optional; heuristic function)\n"
	    << "\t--conv [dist-type] (optional; graph weight conversion)\n"
	    << "\t--checkopt (optional; compare solution costs against "
	       "values in the scen file)\n"
	    << "\t--verbose (optional; prints debugging info when compiled "
	       "with debug symbols)\n"
	    << "\t--filter [num] (default -1; run all instances (-1) or run "
	       "instance num;\n"
#ifdef WARTHOG_POSTHOC
	    << "\t--trace [.trace.yaml file] (optional; write posthoc trace for "
	       "first instance to [file])\n"
#endif
	    << "Invoking the program this way solves all instances in [p2p file]"
	       " with algorithm [alg]\n"
	    << "Currently recognised values for [alg]:\n"
	    << "\tastar, dijkstra\n"
	    << "Currently recognised [dist-type] values:\n"
	    << "\teuclidean, spherical, great_circle, vincenty, exact, "
	       "haversine, fast, approx\n";
}

#ifdef WARTHOG_POSTHOC
#define WARTHOG_POSTHOC_DO(f) f
#else
#define WARTHOG_POSTHOC_DO(f)
#endif

constexpr warthog::geometry::gps_distance
dist_type_to_gps(distance_type D)
{
	switch(D)
	{
	case distance_type::spherical:
		return warthog::geometry::gps_distance::spherical;
	case distance_type::great_circle:
		return warthog::geometry::gps_distance::great_circle;
	case distance_type::vincenty:
		return warthog::geometry::gps_distance::vincenty;
	case distance_type::exact:
		return warthog::geometry::gps_distance::exact;
	case distance_type::haversine:
		return warthog::geometry::gps_distance::haversine;
	case distance_type::fast:
		return warthog::geometry::gps_distance::fast;
	case distance_type::approx:
		return warthog::geometry::gps_distance::approx;
	default:
		if consteval { std::unreachable(); }
		else
		{
			WARTHOG_GCRIT_FMT(
			    "program logic error with dist_type_to_gps, unexpected value "
			    "{}",
			    (int)D);
			std::abort();
		}
	}
}

using distance_type_gps_list = std::integer_sequence<
    distance_type, distance_type::spherical, distance_type::great_circle,
    distance_type::vincenty, distance_type::exact, distance_type::haversine,
    distance_type::fast, distance_type::approx>;

std::expected<distance_type, std::errc>
get_distance_from_string(std::string_view s)
{
	using namespace std::string_view_literals;
	if(s == "euclidean"sv) { return distance_type::euclidean; }
	else if(s == "spherical"sv) { return distance_type::spherical; }
	else if(s == "great_circle"sv) { return distance_type::great_circle; }
	else if(s == "vincenty"sv) { return distance_type::vincenty; }
	else if(s == "exact"sv) { return distance_type::exact; }
	else if(s == "haversine"sv) { return distance_type::haversine; }
	else if(s == "fast"sv) { return distance_type::fast; }
	else if(s == "approx"sv) { return distance_type::approx; }
	else { return std::unexpected(std::errc::invalid_argument); }
}

/// @brief general wrapper around dimacs
struct dimacs_scenario
{
	warthog::io::dimacs_parser parser;
	bool loaded_coords = false;

	std::expected<void, std::errc>
	load_graph(std::string_view graph_file)
	{
		if(!parser.load_graph(graph_file))
		{
			return std::unexpected(std::errc::io_error);
		}
		return {};
	}

	std::expected<void, std::errc>
	load_coord(std::string_view coord_file)
	{
		if(!coord_file.empty())
		{
			if(!parser.load_graph(coord_file))
			{
				return std::unexpected(std::errc::io_error);
			}
			loaded_coords = true;
		}
		return {};
	}

	std::expected<void, std::errc>
	load_scenario(std::string_view scenario_file)
	{
		if(!parser.load_instance(scenario_file))
		{
			return std::unexpected(std::errc::io_error);
		}
		return {};
	}

	std::expected<void, std::errc>
	setup_graph(auto& G)
	{
		if(!dimacs_to_graph(parser, G))
		{
			return std::unexpected(std::errc::invalid_argument);
		}
		return {};
	}
};

template<typename Search>
int
run_experiments(
    Search& algo, std::string alg_name, dimacs_scenario& scen, bool verbose,
    [[maybe_unused]] bool checkopt, std::ostream& out)
{
	WARTHOG_GINFO_FMT("start search with algorithm {}", alg_name);
	warthog::search::search_parameters par;
	warthog::search::solution sol;
	auto* expander = algo.get_expander();
	if(expander == nullptr) return (int)std::errc::invalid_argument;

	out << "id\talg\texpanded\tgenerated\treopen\tsurplus\theapops"
	    << "\tnanos\tplen\tpcost\tscost\n";

	uint32_t i, ie;
	if(filter_id < 0)
	{
		i  = 0;
		ie = scen.parser.num_experiments();
	}
	else
	{
		i  = static_cast<uint32_t>(filter_id);
		ie = std::min(
		    static_cast<uint32_t>(scen.parser.num_experiments()),
		    static_cast<uint32_t>(i + 1));
	}
	for(; i < ie; ++i)
	{
#ifdef WARTHOG_POSTHOC
		std::optional<std::ofstream>
		    trace_stream; // open and pass to trace if used
#endif

		auto& exp = scen.parser.experiments()[i];

		warthog::pack_id startid = static_cast<warthog::pack_id>(exp.source);
		warthog::pack_id goalid  = static_cast<warthog::pack_id>(exp.target);
		warthog::search::problem_instance pi(startid, goalid, verbose);
		sol.reset();

		algo.get_path(&pi, &par, &sol);
		// check for no solution
		if(sol.sum_of_edge_costs_ >= warthog::COST_MAX)
		{
			sol.sum_of_edge_costs_ = -1;
		}

#ifdef WARTHOG_POSTHOC
		if constexpr(std::same_as<
		                 listener_type,
		                 std::remove_cvref_t<decltype(algo.get_listeners())>>)
		{
			if(trace_stream.has_value())
			{
				// close
				std::get<listener_grid>(algo.get_listeners()).close();
			}
		}
#endif

		char value_buffer[64];
		std::string_view value_view = "-";
		if(auto r = warthog::util::to_chars_sig(
		       +value_buffer, +value_buffer + 40, sol.sum_of_edge_costs_, 15);
		   r.ec == std::errc{})
		{
			value_view = std::string_view(+value_buffer, r.ptr - value_buffer);
		}
		out << i << "\t" << alg_name << "\t" << sol.met_.nodes_expanded_
		    << "\t" << sol.met_.nodes_generated_ << "\t"
		    << sol.met_.nodes_reopen_ << "\t" << sol.met_.nodes_surplus_
		    << "\t" << sol.met_.heap_ops_ << "\t"
		    << sol.met_.time_elapsed_nano_.count() << "\t"
		    << (!sol.path_.empty() ? sol.path_.size() - 1 : 0) << "\t"
		    << value_view << "\t-" << std::endl;

		// if(checkopt)
		// {
		// 	if(!check_optimality(sol, exp))
		// 	{
		// 		WARTHOG_GCRIT("search error: failed suboptimal 4");
		// 		return (int)std::errc::result_out_of_range;
		// 	}
		// }
	}

	WARTHOG_GINFO_FMT("search complete; total memory: {}", algo.mem());
	return 0;
}

struct call_with_graph
{
	using graph_uint32 = warthog::domain::static_adj_graph32<
	    warthog::graph::e_out, warthog::grid::spoint32, uint32_t>;
	using graph_double = warthog::domain::static_adj_graph32<
	    warthog::graph::e_out, warthog::grid::spoint32, double>;

	std::variant<graph_uint32, graph_double> G;

	std::expected<void, std::errc>
	setup_graph(dimacs_scenario& scenmgr)
	{
		auto& graph = G.emplace<graph_uint32>();
		return scenmgr.setup_graph(graph);
	}
	template<typename ConvWeight, typename graph_type = graph_double>
	std::expected<void, std::errc>
	setup_graph_conv(dimacs_scenario& scenmgr, ConvWeight&& conv)
	{
		auto& graph = G.emplace<graph_type>();
		if(auto r = scenmgr.setup_graph(graph); !r)
		{
			return std::unexpected(r.error());
		}
		// handle conversion
		auto rcrd = vertex_range<warthog::graph::label>(graph);
		for(auto&& [from, v] : vertex_range(graph) | std::views::enumerate)
		{
			// for each vertex, update edge weight
			if constexpr(graph_type::graph_out())
			{
				for(auto&& [to, label] : std::views::zip(
				        edge_range<warthog::graph::e_out>(graph, v),
				        edge_range_mut<
				            warthog::graph::e_out, warthog::graph::label>(
				            graph, v)))
				{
					label = conv(rcrd[(uint32_t)from], rcrd[(uint32_t)to]);
				}
			}
			// for each vertex, update edge weight
			if constexpr(graph_type::graph_in())
			{
				for(auto&& [to, label] : std::views::zip(
				        edge_range<warthog::graph::e_in>(graph, v),
				        edge_range_mut<
				            warthog::graph::e_in, warthog::graph::label>(
				            graph, v)))
				{
					label = conv(
					    rcrd[(uint32_t)to],
					    rcrd[(uint32_t)from]); // swap to keep consistent with
					                           // out
				}
			}
		}
		return {};
	}
	std::expected<void, std::errc>
	setup_graph_conv_auto(distance_type conv_type, dimacs_scenario& scenmgr)
	{
		if(conv_type == distance_type::euclidean)
		{
			return setup_graph_conv(
			    scenmgr, [](const auto& c1, const auto& c2) {
				    warthog::heuristic::euclidean_get g;
				    auto [x1, y1] = g(c1);
				    auto [x2, y2] = g(c2);
				    return warthog::heuristic::euclidean_heuristic<>::h_value(
				        x1, y1, x2, y2);
			    });
		}
		else
		{
			auto r = warthog::util::choose_integer_sequence<
			    std::expected<bool, std::errc>, distance_type_gps_list>(
			    conv_type,
			    [this,
			     &scenmgr](auto dist_val) -> std::expected<bool, std::errc> {
				    constexpr distance_type D = decltype(dist_val)::value;
				    constexpr warthog::geometry::gps_distance Dg
				        = dist_type_to_gps(D);
				    return setup_graph_conv(
				               scenmgr,
				               [](const auto& c1, const auto& c2) {
					               warthog::heuristic::dimacs_to_latlon g;
					               auto [x1, y1] = g(c1);
					               auto [x2, y2] = g(c2);
					               return warthog::geometry::great_distance<
					                   Dg>(x1, y1, x2, y2);
				               })
				        .transform([]() { return true; });
			    },
			    false);
			if(r)
			{
				if(*r) return {};
				// failed to find match distance_type, continue
			}
			else
			{
				// error
				return std::unexpected(r.error());
			}
		}
		// failed to find matching convert, error
		WARTHOG_GCRIT_FMT(
		    "failed to find matching cost convertion function with value {}",
		    (int)conv_type);
		return std::unexpected(std::errc::state_not_recoverable);
	}

	template<typename RunFunctor>
	int
	call_with_heuristic(
	    RunFunctor&& f, dimacs_scenario& scenmgr, std::string alg_name)
	{
		if(h_function == distance_type::none)
		{
			WARTHOG_GCRIT_FMT(
			    "algorithm {} requires a heuristic function provided by --h",
			    alg_name);
			return (int)std::errc::invalid_argument;
		}

		return std::visit<int>(
		    [&](auto& graph) {
			    return this->call_with_heuristic_graph_(
			        graph, std::forward<RunFunctor>(f), scenmgr, alg_name);
		    },
		    G);
	}

	template<typename Graph, typename RunFunctor>
	int
	call_with_heuristic_graph_(
	    Graph& graph, RunFunctor&& f, dimacs_scenario& scenmgr,
	    std::string alg_name)
	{
		using gps = warthog::geometry::gps_distance;
		using namespace warthog::heuristic;
		std::variant<
		    int, // init empty type
		    euclidean_heuristic<>, great_distance_heuristic<gps::spherical>,
		    great_distance_heuristic<gps::great_circle>,
		    great_distance_heuristic<gps::vincenty>,
		    great_distance_heuristic<gps::exact>,
		    great_distance_heuristic<gps::haversine>,
		    great_distance_heuristic<gps::fast>,
		    great_distance_heuristic<gps::approx>>
		    heuristic_data;
		heuristic_function_wrapper hf;

		// create heuristic wrapper
		if(h_function == distance_type::euclidean)
		{
			hf = heuristic_function_wrapper(
			    &heuristic_data.emplace<euclidean_heuristic<>>(
			        vertex_range<warthog::graph::label>(graph)));
		}
		else
		{
			auto r = warthog::util::choose_integer_sequence<
			    std::expected<bool, std::errc>, distance_type_gps_list>(
			    h_function,
			    [&](auto dist_val) -> std::expected<bool, std::errc> {
				    constexpr distance_type D = decltype(dist_val)::value;
				    constexpr warthog::geometry::gps_distance Dg
				        = dist_type_to_gps(D);
				    hf = heuristic_function_wrapper(
				        &heuristic_data.emplace<great_distance_heuristic<Dg>>(
				            vertex_range<warthog::graph::label>(graph)));
				    return true;
			    },
			    false);
			if(!r) return (int)r.error();
		}
		if(!hf)
		{
			WARTHOG_GCRIT_FMT(
			    "algorithm {} expected heuristic function but recived {}",
			    alg_name, h_function_name);
			return (int)std::errc::invalid_argument;
		}
		return f(graph, hf, scenmgr, alg_name);
	}

	template<typename RunFunctor>
	int
	call_without_heuristic(
	    RunFunctor&& f, dimacs_scenario& scenmgr, std::string alg_name)
	{
		WARTHOG_GWARN_FMT_IF(
		    h_function != distance_type::none,
		    "algorithm {} expected no heuristic function but recived {}",
		    alg_name, h_function_name);
		return std::visit<int>(
		    [&](auto& graph) { return f(graph, scenmgr, alg_name); }, G);
	}
};

struct run_astar_with_graph
{
	template<typename G>
	int
	operator()(
	    G& graph, warthog::heuristic::generic_heuristic_function_wrapper hwrap,
	    dimacs_scenario& scenmgr, std::string alg_name)
	{
		warthog::search::graph_expansion_policy<
		    G, warthog::search::get_graph_cost_cast>
		    expander(&graph);
		// warthog::heuristic::zero_heuristic heuristic;
		warthog::heuristic::generic_heuristic_function_wrapper heuristic(
		    hwrap);
		warthog::util::pqueue_min open;

		/// TODO: update unidirectional_search to be able to store H class as
		/// value (not pointer), will reduce indirection of
		/// generic_heuristic_function_wrapper that is itself an indirection.
		warthog::search::unidirectional_search astar(
		    &heuristic, &expander, &open,
		    listener_type());

		int ret = run_experiments(
		    astar, alg_name, scenmgr, verbose, checkopt, std::cout);
		return ret;
	}
};

struct run_dijkstra_with_graph
{
	template<typename G>
	int
	operator()(G& graph, dimacs_scenario& scenmgr, std::string alg_name)
	{
		warthog::search::graph_expansion_policy<
		    G, warthog::search::get_graph_cost_cast>
		    expander(&graph);
		warthog::heuristic::zero_heuristic heuristic;
		warthog::util::pqueue_min open;

		struct dijkstra_traits
		{
			using observer = listener_type;
			static consteval auto
			ac()
			{
				return warthog::search::admissibility_criteria::optimal;
			}
		};

		warthog::search::unidirectional_search<
	    decltype(heuristic), decltype(expander), decltype(open),
	    dijkstra_traits> dijkstra(
		    &heuristic, &expander, &open,
		    listener_type());
		
		std::cerr << "AC " << (int)std::remove_cvref_t<decltype(dijkstra)>::AC << std::endl;

		int ret = run_experiments(
		    dijkstra, alg_name, scenmgr, verbose, checkopt, std::cout);
		return ret;
	}
};

} // namespace

int
main(int argc, char** argv)
{
#ifndef WARTHOG_GNU_DEBUG
	// setup floating point debug
	feenableexcept(FE_DIVBYZERO|FE_INVALID|FE_OVERFLOW);
#endif

	// parse arguments
	warthog::util::param valid_args[]
	    = {{"alg", required_argument, 0, 0},
	       {"scen", required_argument, 0, 0},
	       {"graph", required_argument, 0, 0},
	       {"coord", required_argument, 0, 0},
	       {"h", required_argument, 0, 0},
	       {"conv", required_argument, 0, 0},
	       // {"gen", required_argument, 0, 3},
	       {"help", no_argument, &print_help, 1},
	       {"checkopt", no_argument, &checkopt, 1},
	       {"verbose", no_argument, &verbose, 1},
	       {"filter", required_argument, &filter_id, 1},
#ifdef WARTHOG_POSTHOC
	       {"trace", required_argument, 0, 0},
#endif
	       {0, 0, 0, 0}};

	warthog::util::cfg cfg;
	cfg.parse_args(argc, argv, "a:b:c:def", valid_args);

	if(argc == 1 || print_help)
	{
		help(std::cout);
		return 0;
	}

	std::string sfile = cfg.get_param_value("scen");
	std::string alg   = cfg.get_param_value("alg");
	// std::string gen = cfg.get_param_value("gen");
	std::string graphfile = cfg.get_param_value("graph");
	std::string coordfile = cfg.get_param_value("coord");

	h_function_name = cfg.get_param_value("h");
	if(!h_function_name.empty())
	{
		if(auto r = get_distance_from_string(h_function_name); r)
		{
			h_function = *r;
		}
		else
		{
			WARTHOG_GCRIT_FMT("unexpected --h param {}", h_function_name);
			return (int)std::errc::invalid_argument;
		}
	}

	g_function_name = cfg.get_param_value("conv");
	if(!g_function_name.empty())
	{
		if(auto r = get_distance_from_string(g_function_name); r)
		{
			g_function = *r;
		}
		else
		{
			WARTHOG_GCRIT_FMT("unexpected --conv param {}", g_function_name);
			return (int)std::errc::invalid_argument;
		}
	}

	// had need of coord file
	if(g_function != distance_type::none || h_function != distance_type::none)
	{
		if(coordfile.empty())
		{
			WARTHOG_GCRIT(
			    "--h and --conv requires a graph coordinate file given by "
			    "--coord");
			return (int)std::errc::invalid_argument;
		}
	}

	if(filter_id == 1)
	{
		if(warthog::util::parse_token(cfg.get_param_value("filter"), filter_id)
		   != std::errc{})
		{
			WARTHOG_GERROR_FMT("invalid --filter argument {}", filter_id);
			return (int)std::errc::invalid_argument;
		}
	}

#ifdef WARTHOG_POSTHOC
	trace_file = cfg.get_param_value("trace");
#endif

	// running experiments
	// if(alg == "" || sfile == "" || graphfile == "")
	// {
	// 	help(std::cout);
	// 	return 0;
	// }

	// load up the instances
	dimacs_scenario dimacs;

	if(auto r = dimacs.load_graph(graphfile); !r)
	{
		WARTHOG_GCRIT("graph file failed to load dimacs");
		return (int)r.error();
	}

	if(auto r = dimacs.load_coord(coordfile); !r)
	{
		WARTHOG_GCRIT("coord file failed to load dimacs");
		return (int)r.error();
	}

	if(auto r = dimacs.load_scenario(sfile); !r)
	{
		WARTHOG_GCRIT("scenario file failed to load dimacs");
		return (int)r.error();
	}

	call_with_graph caller;
	// setup graph
	if(g_function == distance_type::none)
	{
		if(auto r = caller.setup_graph(dimacs); !r)
		{
			WARTHOG_GCRIT("dimacs failed to convert to internal graph");
			return (int)r.error();
		}
	}
	else
	{
		if(auto r = caller.setup_graph_conv_auto(g_function, dimacs); !r)
		{
			WARTHOG_GCRIT_FMT(
			    "dimacs failed to convert to internal graph with --conv {}",
			    g_function_name);
			return (int)r.error();
		}
	}

	if(alg == "astar")
	{
		run_astar_with_graph run;
		return caller.call_with_heuristic(
		    run, dimacs, std::format("astar-{}", h_function_name));
	}
	else if(alg == "dijkstra")
	{
		run_dijkstra_with_graph run;
		return caller.call_without_heuristic(run, dimacs, "dijkstra");
	}
	WARTHOG_GCRIT_FMT("invalid search algorithm: ", alg);
	return (int)std::errc::invalid_argument;
}
